// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#include "front.h"

#include "articlelist.h"
#include "discovery.h"
#include "notifier.h"
#include "readerscheme.h"
#include "sidebarmodel.h"

#include <librssguard/core/feeddownloader.h>
#include <librssguard/core/feedsmodel.h>
#include <librssguard/definitions/definitions.h>
#include <librssguard/exceptions/applicationexception.h>
#include <librssguard/gui/dialogs/formmain.h>
#include <librssguard/miscellaneous/application.h>
#include <librssguard/miscellaneous/feedreader.h>
#include <librssguard/miscellaneous/iofactory.h>
#include <librssguard/miscellaneous/localization.h>
#include <librssguard/miscellaneous/mutex.h>
#include <librssguard/miscellaneous/settings.h>
#include <librssguard/miscellaneous/settingskeys.h>
#include <librssguard/network-web/webfactory.h>
#include <librssguard/services/abstract/cacheforserviceroot.h>
#include <librssguard/services/abstract/category.h>
#include <librssguard/services/abstract/feed.h>
#include <librssguard/services/abstract/serviceentrypoint.h>
#include <librssguard/services/abstract/serviceroot.h>

#include <QClipboard>
#include <QDialog>
#include <QFile>
#include <QGuiApplication>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkCookie>
#include <QNetworkDiskCache>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlNetworkAccessManagerFactory>
#include <QQmlPropertyMap>
#include <QQuickImageProvider>
#include <QQuickWebEngineProfile>
#include <QQuickWindow>
#if defined(KAZETTE_TESTS)
#include <QDialogButtonBox>
#include <QPushButton>
#include <QKeySequence>
#include <QQmlExpression>
#include <qpa/qwindowsysteminterface.h>
#endif
#include <QStandardPaths>
#include <QThreadPool>
#include <QWebEngineCookieStore>
#include <QWebEngineUrlScheme>
#include <QWindow>

#include <algorithm>

namespace {
  constexpr char GROUP_NAME[] = "kazette";

  // Icons of feeds, straight from the engine.
  class ServiceIconProvider : public QQuickImageProvider {
    public:
      ServiceIconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

      QPixmap requestPixmap(const QString& id, QSize* size, const QSize& requested) override {
        const int side = requested.width() > 0 ? requested.width() : 64;
        QPixmap pixmap(side, side);

        pixmap.fill(Qt::transparent);
        for (const ServiceEntryPoint* service : qApp->feedReader()->feedServices()) {
          if (service->code() == id && !service->icon().isNull()) {
            pixmap = service->icon().pixmap(QSize(side, side), 1.0);
            break;
          }
        }
        if (size != nullptr) {
          *size = pixmap.size();
        }
        return pixmap;
      }
  };

  class FeedIconProvider : public QQuickImageProvider {
    public:
      FeedIconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

      QPixmap requestPixmap(const QString& id, QSize* size, const QSize& requested) override {
        const int feed_id = id.section(QLatin1Char('?'), 0, 0).toInt();
        const auto feeds = qApp->feedReader()->feedsModel()->rootItem()->getSubTreeFeeds();
        const int side = requested.width() > 0 ? requested.width() : 32;
        QPixmap pixmap(side, side);

        pixmap.fill(Qt::transparent);
        for (const Feed* feed : feeds) {
          if (feed->id() == feed_id) {
            pixmap = feed->icon().pixmap(QSize(side, side), 1.0);
            break;
          }
        }

        if (size != nullptr) {
          *size = pixmap.size();
        }
        return pixmap;
      }
  };

  // Thumbnails of the list are kept on disk between sessions.
  class CachedNetwork : public QQmlNetworkAccessManagerFactory {
    public:
      QNetworkAccessManager* create(QObject* parent) override {
        auto* manager = new QNetworkAccessManager(parent);
        auto* cache = new QNetworkDiskCache(manager);

        cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) +
                                 QStringLiteral("/kazette/vignettes"));
        cache->setMaximumCacheSize(80 * 1024 * 1024);
        manager->setCache(cache);
        manager->setTransferTimeout(20000);
        return manager;
      }
  };

#if defined(KAZETTE_TESTS)
  // Test builds only. KAZETTE_SCRIPT is a file with one step per line: "delay in ms|QML expression",
  // or "delay|@file.png" for a picture of the window.
  void runTestScript(QQuickWindow* window) {
    QFile file(qEnvironmentVariable("KAZETTE_SCRIPT"));
    int at = 0;

    if (!file.open(QIODevice::ReadOnly)) {
      return;
    }

    const auto lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& line : lines) {
      const QString step = line.section(QLatin1Char('|'), 1);
      at += line.section(QLatin1Char('|'), 0, 0).toInt();
      QTimer::singleShot(at, window, [window, step]() {
        if (step.startsWith(QLatin1Char('@'))) {
          fprintf(stderr, "ESSAI image %s %d\n", qPrintable(step.mid(1)), window->grabWindow().save(step.mid(1)));
          return;
        }
        if (step.startsWith(QLatin1Char('#'))) {
          const QKeyCombination key = QKeySequence(step.mid(1))[0];
          const QString text = key.keyboardModifiers() == Qt::NoModifier ? step.mid(1).toLower() : QString();
          QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(window, QEvent::KeyPress, key.key(), key.keyboardModifiers(), text);
          QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(window, QEvent::KeyRelease, key.key(), key.keyboardModifiers(), text);
          return;
        }
        if (step.startsWith(QLatin1Char('!'))) {
          const QStringList xy = step.mid(1).split(QLatin1Char(','));
          const QPointF at(xy.value(0).toDouble(), xy.value(1).toDouble());
          const QPointF global = window->mapToGlobal(at);
          QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(window, at, global, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
          QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(window, at, global, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
          return;
        }
        if (step.startsWith(QLatin1Char('~'))) {
          // "~p,x,y" presses the button, "~m,x,y" moves, "~r,x,y" releases.
          const QStringList xy = step.mid(3).split(QLatin1Char(','));
          const QPointF at(xy.value(0).toDouble(), xy.value(1).toDouble());
          const QChar what = step.at(1);
          QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(window, at, window->mapToGlobal(at),
            what == QLatin1Char('r') ? Qt::NoButton : Qt::LeftButton,
            what == QLatin1Char('m') ? Qt::NoButton : Qt::LeftButton,
            what == QLatin1Char('m') ? QEvent::MouseMove : what == QLatin1Char('p') ? QEvent::MouseButtonPress : QEvent::MouseButtonRelease);
          return;
        }
        if (step.startsWith(QLatin1Char('&'))) {
          // Picture, then closing, of the dialog of the engine on screen.
          QWidget* dialog = QApplication::activeModalWidget();
          qWarning().noquote() << "ESSAI dialogue" << (dialog ? dialog->metaObject()->className() : "aucun")
                               << (dialog && dialog->windowHandle() && dialog->windowHandle()->transientParent() == window);
          if (dialog != nullptr) {
            dialog->grab().save(step.mid(step.startsWith(QLatin1String("&+")) ? 2 : 1));
            // "&+" validates the dialog instead.
            auto* ok = dialog->findChild<QDialogButtonBox*>();
            if (step.startsWith(QLatin1String("&+")) && ok != nullptr && ok->button(QDialogButtonBox::Ok) != nullptr) {
              QMetaObject::invokeMethod(ok->button(QDialogButtonBox::Ok), "click", Qt::QueuedConnection);
            }
            else {
              QMetaObject::invokeMethod(dialog, "reject", Qt::QueuedConnection);
            }
          }
          return;
        }
        QQmlExpression expression(qmlContext(window), window, step);
        const QVariant value = expression.evaluate();
        fprintf(stderr, "ESSAI %s => %s\n", qPrintable(step),
                expression.hasError() ? qPrintable(expression.error().toString())
                                      : QJsonDocument::fromVariant(QVariantList{value}).toJson(QJsonDocument::Compact).constData());
      });
    }
  }
#endif

  QString errorText(const std::exception_ptr& ptr) {
    try {
      std::rethrow_exception(ptr);
    }
    catch (const ApplicationException& ex) {
      return ex.message();
    }
    catch (const std::exception& ex) {
      return QString::fromLocal8Bit(ex.what());
    }
    catch (...) {
      return Front::tr("Unknown error");
    }
  }
} // namespace

void Front::registerScheme() {
  QWebEngineUrlScheme scheme(ReaderScheme::NAME);
  scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
  QWebEngineUrlScheme::registerScheme(scheme);
}

Front::Front(QObject* parent)
  : QObject(parent), m_sidebar(new SidebarModel(this)), m_articles(new ArticleList(m_sidebar, this)),
    m_prefs(new QQmlPropertyMap(this)), m_scheme(new ReaderScheme(this)),
    m_readerProfile(new QQuickWebEngineProfile(this)), m_webProfile(new QQuickWebEngineProfile(this)) {
  setupPrefs();
  m_notifier = new Notifier(m_prefs, this);
  m_discovery = new Discovery(m_sidebar, this);
  connect(m_notifier, &Notifier::refreshRequested, this, &Front::refresh);
  connect(m_notifier, &Notifier::quitRequested, this, &Front::quit);
  connect(m_notifier, &Notifier::messageReceived, this, [this](const QString& text) {
    emit notify(text, false);
  });
  connect(m_discovery, &Discovery::feedsAdded, this, [](const QList<Feed*>& feeds) {
    qApp->feedReader()->updateFeeds(feeds);
  });
  connect(m_discovery, &Discovery::syncNeeded, this, [this](ServiceRoot* account) {
    m_fetchAfterSync = true;
    account->requestSyncIn();
  });

  // Articles: nothing is stored, no cookie survives. Web pages: usual persistent profile.
  m_readerProfile->setOffTheRecord(true);
  m_readerProfile->setPersistentCookiesPolicy(QQuickWebEngineProfile::NoPersistentCookies);
  m_readerProfile->installUrlSchemeHandler(ReaderScheme::NAME, m_scheme);
  m_webProfile->setStorageName(QStringLiteral("kazette-web"));
  m_webProfile->setOffTheRecord(false);
  // Sessions of sites with a subscription last as long as the site allows.
  m_webProfile->setPersistentCookiesPolicy(QQuickWebEngineProfile::ForcePersistentCookies);

  auto* reader = qApp->feedReader();
  auto* feeds = reader->feedsModel();

  connect(feeds, &FeedsModel::dataChangeNotificationTriggered, this, &Front::onDataChange);
  connect(feeds, &QAbstractItemModel::rowsInserted, this, &Front::accountsChanged);
  connect(feeds, &QAbstractItemModel::rowsRemoved, this, &Front::accountsChanged);
  connect(m_articles, &ArticleList::stateChanged, this, &Front::refreshArticleState);

  // Read and starred states reach the server shortly after the last change.
  m_pushTimer.setSingleShot(true);
  m_pushTimer.setInterval(4000);
  connect(&m_pushTimer, &QTimer::timeout, this, &Front::pushStates);
  connect(m_articles, &ArticleList::stateChanged, &m_pushTimer, qOverload<>(&QTimer::start));

  connect(reader, &FeedReader::feedUpdatesStarted, this, [this]() {
    m_busy = true;
    m_progress = 0;
    emit progressChanged();
  });
  connect(reader, &FeedReader::feedUpdatesProgress, this, [this](const Feed*, int current, int total) {
    m_progress = total > 0 ? double(current) / total : 0;
    emit progressChanged();
  });
  connect(reader, &FeedReader::feedUpdatesFinished, this, [this](const FeedDownloadResults& results) {
    m_busy = false;
    emit progressChanged();
    m_sidebar->scheduleRebuild();
    loadSelected(m_articleId);

    if (const auto failed = results.erroredFeeds().size(); failed > 0) {
      emit notify(tr("%n feeds could not be refreshed", nullptr, int(failed)), false);
    }
  });

  // The first view opens on unread articles as soon as an account is there.
  connect(m_sidebar, &SidebarModel::rebuilt, this, [this]() {
    if (m_sidebar->itemForKey(m_selectedKey) != nullptr) {
      return;
    }

    const auto roots = qApp->feedReader()->feedsModel()->serviceRoots();

    if (roots.isEmpty()) {
      if (!m_selectedKey.isEmpty()) {
        select({});
      }
      return;
    }

    const QString saved = m_prefs->value(QStringLiteral("lastKey")).toString();
    select(m_sidebar->itemForKey(saved) != nullptr ? saved : SidebarModel::keyOf(roots.constFirst()));
  });
}

Front::~Front() {
  delete m_engine;
}

void Front::setupPrefs() {
  const QVariantMap defaults = {{"fontSize", 18},
                                {"fontFamily", "sans"},
                                {"lineWidth", 720},
                                {"unreadOnly", true},
                                {"oldestFirst", false},
                                {"thumbnails", true},
                                {"compact", false},
                                {"sidebarOnlyUnread", false},
                                {"sidebarVisible", true},
                                {"sidebarWidth", 250},
                                {"listWidth", 380},
                                {"windowWidth", 1320},
                                {"windowHeight", 840},
                                {"maximized", false},
                                {"background", true},
                                {"trayMode", "unread"},
                                {"sites", QStringList()},
                                {"trayColor", "auto"},
                                {"interests", QStringList()},
                                {"discoverLanguage", QString()},
                                {"alwaysFull", QStringList()},
                                {"collapsed", QStringList()},
                                {"lastKey", QString()}};

  for (auto it = defaults.cbegin(); it != defaults.cend(); ++it) {
    QVariant value = qApp->settings()->value(QString::fromLatin1(GROUP_NAME), it.key(), it.value());

    // The settings file stores text only: give the original type back to QML.
    value.convert(it.value().metaType());
    m_prefs->insert(it.key(), value);
  }

  m_sidebar->setCollapsed(m_prefs->value(QStringLiteral("collapsed")).toStringList());
  m_sidebar->setOnlyUnread(m_prefs->value(QStringLiteral("sidebarOnlyUnread")).toBool());
  m_articles->setUnreadOnly(m_prefs->value(QStringLiteral("unreadOnly")).toBool());
  m_articles->setOldestFirst(m_prefs->value(QStringLiteral("oldestFirst")).toBool());

  connect(m_sidebar, &SidebarModel::collapsedChanged, this, [](const QStringList& keys) {
    qApp->settings()->setValue(QString::fromLatin1(GROUP_NAME), QStringLiteral("collapsed"), keys);
  });
  connect(m_prefs, &QQmlPropertyMap::valueChanged, this, [this](const QString& key, const QVariant& value) {
    qApp->settings()->setValue(QString::fromLatin1(GROUP_NAME), key, value);

    if (key == QLatin1String("unreadOnly")) {
      m_articles->setUnreadOnly(value.toBool());
      reload();
    }
    else if (key == QLatin1String("oldestFirst")) {
      m_articles->setOldestFirst(value.toBool());
      reload();
    }
    else if (key == QLatin1String("sidebarOnlyUnread")) {
      m_sidebar->setOnlyUnread(value.toBool());
    }
  });
}

bool Front::show() {
  m_engine = new QQmlApplicationEngine();
  m_engine->addImageProvider(QStringLiteral("flux"), new FeedIconProvider());
  m_engine->addImageProvider(QStringLiteral("services"), new ServiceIconProvider());
  m_engine->setNetworkAccessManagerFactory(new CachedNetwork());
  m_engine->rootContext()->setContextProperty(QStringLiteral("front"), this);
  m_engine->load(QUrl(QStringLiteral("qrc:/kazette/Main.qml")));

  if (m_engine->rootObjects().isEmpty()) {
    return false;
  }

  m_window = qobject_cast<QQuickWindow*>(m_engine->rootObjects().constFirst());
  // The engine raises this window instead of its own one, see FormMain::display().
  qApp->setProperty("frontWindow", QVariant::fromValue<QObject*>(m_window));
  qApp->installEventFilter(this);
  emit pixelRatioChanged();
  m_notifier->setWindow(m_window);
  // The window decides by itself whether closing it ends the program.
  QGuiApplication::setQuitOnLastWindowClosed(false);
  m_sidebar->rebuild();
#if defined(KAZETTE_TESTS)
  runTestScript(m_window);
#endif
  return m_window != nullptr;
}

QObject* Front::sidebar() const {
  return m_sidebar;
}
QObject* Front::articles() const {
  return m_articles;
}
QObject* Front::prefs() const {
  return m_prefs;
}
QObject* Front::notifier() const {
  return m_notifier;
}
QObject* Front::discovery() const {
  return m_discovery;
}
QVariantMap Front::about() const {
  return {{"author", QStringLiteral(APP_AUTHOR)},
          {"email", QStringLiteral(APP_EMAIL)},
          {"url", QStringLiteral(APP_URL)},
          {"engine", QStringLiteral("RSS Guard " APP_VERSION)},
          {"engineAuthor", QStringLiteral(APP_ENGINE_AUTHOR)},
          {"engineUrl", QStringLiteral(APP_ENGINE_URL)},
          {"model", QStringLiteral(KAZETTE_LLM)},
          {"tool", QStringLiteral(KAZETTE_LLM_TOOL)},
          {"revision", QStringLiteral(APP_REVISION)},
          {"qt", QString::fromLatin1(qVersion())}};
}
QObject* Front::readerProfile() const {
  return m_readerProfile;
}
QObject* Front::webProfile() const {
  return m_webProfile;
}

bool Front::hasAccounts() const {
  return !qApp->feedReader()->feedsModel()->serviceRoots().isEmpty();
}

// ---- Selection and list

void Front::select(const QString& key) {
  RootItem* item = m_sidebar->itemForKey(key);

  m_selectedKey = item != nullptr ? key : QString();
  m_sidebar->setSelectedKey(m_selectedKey);

  if (item != nullptr) {
    qApp->settings()->setValue(QString::fromLatin1(GROUP_NAME), QStringLiteral("lastKey"), key);
  }

  const int row = m_sidebar->rowForKey(m_selectedKey);
  m_selectedTitle = row >= 0 ? m_sidebar->data(m_sidebar->index(row), SidebarModel::TitleRole).toString()
                             : (item != nullptr ? item->title() : QString());

  emit selectionChanged();
  emit selectionTitleChanged();
  loadSelected(0);
}

void Front::reload() {
  loadSelected(m_articleId);
}

void Front::searchText(const QString& text) {
  m_articles->setSearch(text);
  emit listReloaded(m_articleId);
}

void Front::loadSelected(int keep_id) {
  RootItem* item = m_sidebar->itemForKey(m_selectedKey);

  // The additional article must belong to the list being shown.
  m_articles->load(item, keep_id > 0 && m_articles->item() == item && m_articles->rowForId(keep_id) >= 0 ? keep_id : 0);
  emit listReloaded(m_articleId);
}

void Front::onDataChange(RootItem* item, FeedsModel::ExternalDataChange change) {
  Q_UNUSED(item)
  m_sidebar->scheduleRebuild();

  if (change == FeedsModel::ExternalDataChange::AccountSyncedIn) {
    // Items were replaced: find the same one again by its key.
    QMetaObject::invokeMethod(
      this,
      [this]() {
        m_sidebar->rebuild();
        reload();
        if (m_fetchAfterSync) {
          m_fetchAfterSync = false;
          refresh();
          suggestDiscovery();
        }
      },
      Qt::QueuedConnection);
    return;
  }

  if (change == FeedsModel::ExternalDataChange::FeedFetchFinished) {
    // Handled once, when all feeds are done.
    return;
  }

  QMetaObject::invokeMethod(this, &Front::reload, Qt::QueuedConnection);
}

// ---- Article

void Front::openRow(int row) {
  const Message* msg = m_articles->message(row);

  if (msg == nullptr) {
    return;
  }

  const bool same = m_articleId == msg->m_id;

  m_message = *msg;
  m_articleId = msg->m_id;

  if (!msg->m_isRead) {
    m_articles->setRead(m_articleId, true);
    m_message.m_isRead = true;
  }

  if (!same) {
    m_loadingFull = false;
    m_showFull = m_prefs->value(QStringLiteral("alwaysFull")).toStringList().contains(fullTextKey()) ||
                 isConnected(m_message.m_url);
    render();

    if (m_showFull && !m_fullTexts.contains(m_articleId)) {
      fetchFull();
    }
  }
}

void Front::closeArticle() {
  m_articleId = 0;
  m_article.clear();
  m_readerUrl.clear();
  emit articleChanged();
  emit readerUrlChanged();
}

void Front::refreshArticleState() {
  if (const Message* msg = m_articles->messageById(m_articleId); msg != nullptr && !m_article.isEmpty()) {
    m_message.m_isRead = msg->m_isRead;
    m_message.m_isImportant = msg->m_isImportant;
    m_article[QStringLiteral("isRead")] = msg->m_isRead;
    m_article[QStringLiteral("isStarred")] = msg->m_isImportant;
    emit articleChanged();
  }
}

QString Front::fullTextKey() const {
  return QStringLiteral("%1/%2").arg(QString::number(m_message.m_accountId), m_message.m_feedCustomId);
}

void Front::render() {
  const QUrl base(m_message.m_url);
  const bool full = m_showFull && m_fullTexts.contains(m_articleId);
  CleanArticle clean = ArticleHtml::clean(full ? m_fullTexts.value(m_articleId) : m_message.m_contents, base, full);
  const QString title = ArticleHtml::plainText(m_message.m_title);

  m_article = {{"id", m_articleId},
               {"title", title.isEmpty() ? tr("Untitled") : title},
               {"url", m_message.m_url},
               {"site", siteOf(m_message.m_url)},
               {"connected", isConnected(m_message.m_url)},
               {"feedTitle", m_message.m_feedTitle},
               {"isRead", m_message.m_isRead},
               {"isStarred", m_message.m_isImportant},
               {"full", m_showFull},
               {"alwaysFull", m_prefs->value(QStringLiteral("alwaysFull")).toStringList().contains(fullTextKey())}};

  m_scheme->setPage(pageFor(clean).toUtf8());
  // A new address for each rendering, otherwise the view would not load again.
  m_readerUrl = QUrl(QStringLiteral("kazette://article/%1?%2").arg(m_articleId).arg(++m_revision));
  emit articleChanged();
  emit readerUrlChanged();
}

QString Front::pageFor(const CleanArticle& article) const {
  QFile style(QStringLiteral(":/kazette/reader.css"));
  style.open(QIODevice::ReadOnly);

  const QUrl url(m_message.m_url);
  const bool linked = url.scheme().startsWith(QLatin1String("http"));
  const QString href = QString::fromUtf8(url.toEncoded()).toHtmlEscaped();
  const QString title = ArticleHtml::plainText(m_message.m_title).toHtmlEscaped();
  const int minutes = qMax(1, qRound(article.words / 220.0));
  QStringList meta;

  if (!m_message.m_author.trimmed().isEmpty()) {
    meta << ArticleHtml::plainText(m_message.m_author).toHtmlEscaped();
  }

  const QDateTime created = m_message.m_created.toLocalTime();
  meta << QLocale().toString(created.date(), QLocale::LongFormat) + QStringLiteral(", ") +
            QLocale().toString(created.time(), QLocale::ShortFormat);
  if (article.words > 80) {
    meta << tr("%1 min read").arg(minutes);
  }

  QString media, cover;

  for (const auto& enclosure : m_message.m_enclosures) {
    const QUrl link(enclosure->url());
    const QString src = QString::fromUtf8(link.toEncoded()).toHtmlEscaped();

    if (!link.scheme().startsWith(QLatin1String("http"))) {
      continue;
    }
    if (enclosure->mimeType().startsWith(QLatin1String("audio/"))) {
      media += QStringLiteral("<audio controls preload=\"none\" src=\"%1\"></audio>").arg(src);
    }
    else if (enclosure->mimeType().startsWith(QLatin1String("video/"))) {
      media += QStringLiteral("<video controls preload=\"none\" src=\"%1\"></video>").arg(src);
    }
    else if (enclosure->mimeType().startsWith(QLatin1String("image/"))) {
      if (cover.isEmpty() && article.firstImage.isEmpty()) {
        cover = QStringLiteral("<img class=\"couverture\" src=\"%1\" alt=\"\">").arg(src);
      }
    }
    else {
      media += QStringLiteral("<a class=\"piece\" href=\"%1\">%2</a>")
                 .arg(src, link.fileName().isEmpty() ? link.host().toHtmlEscaped() : link.fileName().toHtmlEscaped());
    }
  }

  QString page = QStringLiteral(
    "<!doctype html><html style=\"%1\"><head><meta charset=\"utf-8\">"
    // Second barrier after the whitelist: no script, frame, form or font can come from an article.
    "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; img-src http: https: data:; "
    "media-src http: https:; style-src 'unsafe-inline'; form-action 'none'; base-uri 'none'\">"
    "<meta name=\"referrer\" content=\"no-referrer\"><title>").arg(m_readerStyle.toHtmlEscaped());
  page += title + "</title><style>" + QString::fromUtf8(style.readAll()) + "</style></head><body><article><header>";
  page += "<p class=\"source\">" + m_message.m_feedTitle.toHtmlEscaped() + "</p><h1>";
  page += linked ? QString("<a href=\"" + href + "\">" + title + "</a>") : title;
  page += "</h1><p class=\"meta\">" + meta.join(QStringLiteral("<i>·</i>")) + "</p></header>";
  page += cover + media + "<main>" + article.html + "</main>";

  if (linked) {
    page += "<footer><a href=\"" + href + "\">" + tr("Read on %1").arg(url.host()).toHtmlEscaped() + "&ensp;↗</a></footer>";
  }

  return page + "</article></body></html>";
}

void Front::fetchFull() {
  const int id = m_articleId;
  const QUrl url(m_message.m_url);

  if (!url.scheme().startsWith(QLatin1String("http"))) {
    m_showFull = false;
    render();
    return;
  }

  m_loadingFull = true;
  emit articleChanged();

  if (isConnected(m_message.m_url)) {
    // The page is loaded with the session of the user, see PageFetcher.qml.
    m_pages.insert(id, url);
    emit pageWanted(id, url.toString());
  }
  else {
    extract(id, url, {});
  }
}

void Front::pageLoaded(int id, const QString& html) {
  if (const QUrl url = m_pages.take(id); url.isValid()) {
    // Without the page, the public version is better than nothing.
    extract(id, url, html);
  }
}

void Front::extract(int id, const QUrl& url, const QString& html) {
  QPointer<Front> self(this);

  QThreadPool::globalInstance()->start([self, id, url, html]() {
    QString text, error;

    try {
      if (html.isEmpty()) {
        text = FeedReader::getFullArticle(nullptr, url, ArticleFetchFormat::ReadableHtml);
      }
      else {
        text = IOFactory::startProcessGetOutput(QCoreApplication::applicationDirPath() +
                                                  QStringLiteral("/rssguard-article-extractor"),
                                                {QStringLiteral("--format=html"), url.toString()},
                                                QString::fromUtf8(QJsonDocument(QJsonObject{{"html", html}}).toJson()))
                 .trimmed();
        if (text.isEmpty()) {
          throw ApplicationException(tr("Full text not available for this article"));
        }
      }
    }
    catch (...) {
      error = errorText(std::current_exception());
    }

    QMetaObject::invokeMethod(
      QCoreApplication::instance(),
      [self, id, text, error]() {
        if (self.isNull()) {
          return;
        }

        if (error.isEmpty()) {
          self->m_fullTexts.insert(id, text);
        }

        if (self->m_articleId != id) {
          return;
        }

        self->m_loadingFull = false;
        if (!error.isEmpty()) {
          self->m_showFull = false;
          emit self->notify(tr("Full text not available for this article"), false);
        }
        self->render();
      },
      Qt::QueuedConnection);
  });
}

// ---- Sites with a subscription

QString Front::siteOf(const QString& url) const {
  const QString host = QUrl(url).host().toLower();
  const QStringList parts = host.split(QLatin1Char('.'), Qt::SkipEmptyParts);

  if (parts.size() <= 2 || !QHostAddress(host).isNull()) {
    return host;
  }

  // "www.lemonde.fr" -> "lemonde.fr", "www.bbc.co.uk" -> "bbc.co.uk"
  static const QSet<QString> second_level = {QStringLiteral("co"), QStringLiteral("com"), QStringLiteral("org"),
                                             QStringLiteral("net"), QStringLiteral("gov"), QStringLiteral("gouv"),
                                             QStringLiteral("edu"), QStringLiteral("ac"), QStringLiteral("or"),
                                             QStringLiteral("ne"), QStringLiteral("go")};
  const bool deep = parts.last().size() == 2 && second_level.contains(parts.at(parts.size() - 2));

  return parts.mid(parts.size() - (deep ? 3 : 2)).join(QLatin1Char('.'));
}

bool Front::isConnected(const QString& url) const {
  const QString site = siteOf(url);

  return !site.isEmpty() && m_prefs->value(QStringLiteral("sites")).toStringList().contains(site);
}

void Front::setSites(QStringList sites) {
  sites.sort();
  m_prefs->insert(QStringLiteral("sites"), sites);
  // Changes made from C++ are not announced by the map.
  qApp->settings()->setValue(QString::fromLatin1(GROUP_NAME), QStringLiteral("sites"), sites);
  m_fullTexts.clear();
  m_pages.clear();
  m_loadingFull = false;

  if (m_articleId != 0) {
    m_showFull = isConnected(m_message.m_url);
    render();
    if (m_showFull) {
      fetchFull();
    }
  }
}

void Front::connectSite(const QString& url) {
  QStringList sites = m_prefs->value(QStringLiteral("sites")).toStringList();
  const QString site = siteOf(url);

  if (!site.isEmpty() && !sites.contains(site)) {
    sites << site;
  }
  setSites(sites);
}

void Front::disconnectSite(const QString& site) {
  QStringList sites = m_prefs->value(QStringLiteral("sites")).toStringList();
  QWebEngineCookieStore* store = m_webProfile->cookieStore();
  auto* listener = new QObject(this);

  // The store lists its cookies one by one.
  connect(store, &QWebEngineCookieStore::cookieAdded, listener, [store, site](const QNetworkCookie& cookie) {
    QString domain = cookie.domain().toLower();

    if (domain.startsWith(QLatin1Char('.'))) {
      domain = domain.mid(1);
    }
    if (domain == site || domain.endsWith(QLatin1Char('.') + site)) {
      store->deleteCookie(cookie);
    }
  });
  store->loadAllCookies();
  QTimer::singleShot(3000, listener, &QObject::deleteLater);

  sites.removeAll(site);
  setSites(sites);
  emit notify(tr("Signed out of %1").arg(site), false);
}

void Front::toggleFullText() {
  if (m_articleId == 0 || m_loadingFull) {
    return;
  }

  m_showFull = !m_showFull;

  if (m_showFull && !m_fullTexts.contains(m_articleId)) {
    m_article[QStringLiteral("full")] = true;
    fetchFull();
  }
  else {
    render();
  }
}

void Front::toggleAlwaysFullText() {
  if (m_articleId == 0) {
    return;
  }

  QStringList keys = m_prefs->value(QStringLiteral("alwaysFull")).toStringList();
  const bool enable = !keys.contains(fullTextKey());

  if (enable) {
    keys.append(fullTextKey());
  }
  else {
    keys.removeAll(fullTextKey());
  }

  m_prefs->insert(QStringLiteral("alwaysFull"), keys);
  qApp->settings()->setValue(QString::fromLatin1(GROUP_NAME), QStringLiteral("alwaysFull"), keys);
  m_article[QStringLiteral("alwaysFull")] = enable;
  emit articleChanged();

  if (enable != m_showFull) {
    toggleFullText();
  }
}

void Front::toggleRead(int id) {
  if (const Message* msg = m_articles->messageById(id); msg != nullptr) {
    m_articles->setRead(id, !msg->m_isRead);
  }
}

void Front::toggleStar(int id) {
  m_articles->toggleStar(id);
}

void Front::markListRead() {
  m_undoIds = m_articles->setRead(m_articles->unreadIds(), true);
  m_undoMoves.clear();

  if (!m_undoIds.isEmpty()) {
    emit notify(tr("%n articles marked as read", nullptr, int(m_undoIds.size())), true);
  }
}

void Front::undo() {
  if (m_undoMoves.isEmpty()) {
    m_articles->setRead(m_undoIds, false);
    m_undoIds.clear();
    return;
  }

  if (!qApp->feedUpdateLock()->tryLock()) {
    emit notify(tr("A refresh is in progress, try again in a moment"), true);
    return;
  }

  QString error;

  for (const auto& [feed_key, folder_key] : std::as_const(m_undoMoves)) {
    RootItem* feed = m_sidebar->itemForKey(feed_key);
    RootItem* folder = m_sidebar->itemForKey(folder_key);

    if (error.isEmpty() && feed != nullptr && folder != nullptr) {
      error = organize(feed, "moveFeed", folder);
    }
  }

  RootItem* created = m_sidebar->itemForKey(m_undoFolder);

  if (error.isEmpty() && created != nullptr && created->childCount() == 0) {
    if (m_articles->item() == created) {
      m_articles->load(nullptr);
    }
    QMetaObject::invokeMethod(created->account(),
                              "removeEmptyFolder",
                              Q_RETURN_ARG(QString, error),
                              Q_ARG(RootItem*, created));
  }

  qApp->feedUpdateLock()->unlock();
  m_undoMoves.clear();
  m_undoFolder.clear();
  afterMove();

  if (!error.isEmpty()) {
    emit notify(tr("Cannot move: %1").arg(error), false);
  }
}

// ---- Feeds and folders

bool Front::organizes(const RootItem* item) const {
  return item != nullptr && item->account() != nullptr &&
         item->account()->metaObject()->indexOfMethod("moveFeed(RootItem*,RootItem*)") >= 0;
}

bool Front::canMove(const QString& feed_key) const {
  const RootItem* feed = m_sidebar->itemForKey(feed_key);
  return feed != nullptr && feed->kind() == RootItem::Kind::Feed && organizes(feed);
}

bool Front::canRename(const QString& folder_key) const {
  const RootItem* folder = m_sidebar->itemForKey(folder_key);
  return folder != nullptr && folder->kind() == RootItem::Kind::Category && organizes(folder);
}

QString Front::dropEffect(const QString& feed_key, const QString& target_key) const {
  const RootItem* feed = m_sidebar->itemForKey(feed_key);
  const RootItem* target = target_key.isEmpty() && feed != nullptr ? feed->account() : m_sidebar->itemForKey(target_key);

  if (feed == nullptr || target == nullptr || feed == target || feed->account() != target->account()) {
    return {};
  }

  switch (target->kind()) {
    case RootItem::Kind::Category:
      return feed->parent() == target ? QString() : QStringLiteral("folder");
    case RootItem::Kind::Feed:
      return QStringLiteral("group");
    case RootItem::Kind::ServiceRoot:
      return feed->parent() == target ? QString() : QStringLiteral("top");
    default:
      return {};
  }
}

QString Front::organize(RootItem* item, const char* method, RootItem* target) {
  QString error;

  if (!QMetaObject::invokeMethod(item->account(),
                                 method,
                                 Q_RETURN_ARG(QString, error),
                                 Q_ARG(RootItem*, item),
                                 Q_ARG(RootItem*, target))) {
    error = tr("This account does not allow it");
  }

  return error;
}

RootItem* Front::createFolder(RootItem* parent, QString& error) {
  ServiceRoot* account = parent->account();
  QStringList titles;
  QSet<int> known;

  for (const Category* category : account->getSubTreeCategories()) {
    titles << category->title();
    known << category->id();
  }

  QString title = tr("New folder");
  for (int i = 2; titles.contains(title, Qt::CaseInsensitive); i++) {
    title = tr("New folder") + QStringLiteral(" %1").arg(i);
  }

  QMetaObject::invokeMethod(account,
                            "createFolder",
                            Q_RETURN_ARG(QString, error),
                            Q_ARG(QString, title),
                            Q_ARG(RootItem*, parent));

  for (Category* category : account->getSubTreeCategories()) {
    if (!known.contains(category->id())) {
      return category;
    }
  }

  return nullptr;
}

void Front::afterMove() {
  m_sidebar->rebuild();
  // The content of the folder being read may have changed.
  reload();
}

void Front::dropFeed(const QString& feed_key, const QString& target_key) {
  const QString effect = dropEffect(feed_key, target_key);

  if (effect.isEmpty() || !canMove(feed_key)) {
    return;
  }
  if (!qApp->feedUpdateLock()->tryLock()) {
    emit notify(tr("A refresh is in progress, try again in a moment"), false);
    return;
  }

  RootItem* feed = m_sidebar->itemForKey(feed_key);
  RootItem* target = target_key.isEmpty() ? feed->account() : m_sidebar->itemForKey(target_key);
  RootItem* folder = target;
  QString error;

  m_undoIds.clear();
  m_undoMoves.clear();
  m_undoFolder.clear();

  if (effect == QLatin1String("group")) {
    folder = createFolder(target->parent(), error);
    m_undoFolder = SidebarModel::keyOf(folder);
  }

  QList<RootItem*> feeds;
  if (effect == QLatin1String("group")) {
    feeds << target;
  }
  feeds << feed;

  for (RootItem* item : std::as_const(feeds)) {
    const QString from = SidebarModel::keyOf(item->parent());

    if (error.isEmpty() && folder != nullptr) {
      error = organize(item, "moveFeed", folder);
      if (error.isEmpty()) {
        m_undoMoves.append({SidebarModel::keyOf(item), from});
      }
    }
  }

  qApp->feedUpdateLock()->unlock();
  afterMove();

  if (!error.isEmpty() || folder == nullptr) {
    emit notify(tr("Cannot move: %1").arg(error), false);
    return;
  }

  emit notify(effect == QLatin1String("top") ? tr("“%1” is out of its folder").arg(feed->title())
                                              : tr("“%1” is now in “%2”").arg(feed->title(), folder->title()),
              true);

  if (effect == QLatin1String("group")) {
    emit folderCreated(m_undoFolder, folder->title());
  }
}

QString Front::renameFolder(const QString& folder_key, const QString& title) {
  RootItem* folder = m_sidebar->itemForKey(folder_key);
  const QString name = title.simplified();
  QString error;

  if (folder == nullptr || !canRename(folder_key) || name.isEmpty() || name == folder->title()) {
    return {};
  }
  if (!qApp->feedUpdateLock()->tryLock()) {
    return tr("A refresh is in progress, try again in a moment");
  }

  QMetaObject::invokeMethod(folder->account(),
                            "renameFolder",
                            Q_RETURN_ARG(QString, error),
                            Q_ARG(RootItem*, folder),
                            Q_ARG(QString, name));
  qApp->feedUpdateLock()->unlock();
  m_sidebar->rebuild();

  if (m_selectedKey == folder_key) {
    m_selectedTitle = folder->title();
    emit selectionTitleChanged();
  }

  return error;
}

void Front::markItemRead(const QString& key) {
  if (key == m_selectedKey) {
    markListRead();
  }
  else if (RootItem* item = m_sidebar->itemForKey(key); item != nullptr) {
    qApp->feedReader()->feedsModel()->markItemRead(item, RootItem::ReadStatus::Read);
  }
}

void Front::openExternally(const QString& url) {
  const QUrl target(url);
  const QString scheme = target.scheme().toLower();

  // Links come from untrusted articles: only web and mail addresses leave the application.
  if (scheme == QLatin1String("http") || scheme == QLatin1String("https") || scheme == QLatin1String("mailto")) {
    qApp->web()->openUrlInExternalBrowser(target);
  }
}

void Front::copy(const QString& text) {
  QGuiApplication::clipboard()->setText(text);
  emit notify(tr("Copied"), false);
}

// ---- Updates

void Front::pushStates() {
  if (!qApp->feedUpdateLock()->tryLock()) {
    // An update is running: it sends the states too, check again later.
    m_pushTimer.start();
    return;
  }

  qApp->feedUpdateLock()->unlock();

  QList<CacheForServiceRoot*> caches;
  for (ServiceRoot* root : qApp->feedReader()->feedsModel()->serviceRoots()) {
    if (auto* cache = root->toCache(); cache != nullptr && cache->hasCachedData()) {
      caches.append(cache);
    }
  }

  if (!caches.isEmpty()) {
    qApp->feedReader()->synchronizeMessageData(caches);
  }
}

void Front::refresh() {
  qApp->feedReader()->updateAllFeeds();
}

void Front::refreshItem(const QString& key) {
  if (RootItem* item = m_sidebar->itemForKey(key); item != nullptr) {
    qApp->feedReader()->updateFeeds(item->getSubTreeFeeds());
  }
}

void Front::stopRefresh() {
  qApp->feedReader()->stopRunningFeedUpdate();
}

void Front::syncSubscriptions() {
  if (m_busy) {
    emit notify(tr("A refresh is in progress, try again in a moment"), false);
    return;
  }

  for (ServiceRoot* root : qApp->feedReader()->feedsModel()->serviceRoots()) {
    if (root->isSyncable()) {
      m_fetchAfterSync = true;
      root->requestSyncIn();
    }
  }
}

// ---- Accounts and subscriptions

QString Front::connectNextcloud(const QString& url, const QString& user, const QString& password) {
  QString address = url.trimmed();

  if (!address.contains(QLatin1String("://"))) {
    address.prepend(QLatin1String("https://"));
  }

  // Accept an address copied from the browser.
  for (const QString& tail : {QStringLiteral("/index.php/apps"), QStringLiteral("/apps/"), QStringLiteral("/index.php")}) {
    if (const auto pos = address.indexOf(tail); pos > 0) {
      address.truncate(pos);
    }
  }

  if (!QUrl(address).isValid() || QUrl(address).host().isEmpty()) {
    return tr("This address is not valid.");
  }

  for (ServiceEntryPoint* service : qApp->feedReader()->feedServices()) {
    auto* plugin = dynamic_cast<QObject*>(service);

    if (service->code() != QLatin1String("nextcloud") || plugin == nullptr) {
      continue;
    }

    QString error;
    QMetaObject::invokeMethod(plugin,
                              "testAccount",
                              Q_RETURN_ARG(QString, error),
                              Q_ARG(QString, address),
                              Q_ARG(QString, user),
                              Q_ARG(QString, password));

    if (!error.isEmpty()) {
      return error;
    }

    try {
      QObject* root = nullptr;
      QMetaObject::invokeMethod(plugin,
                                "createAccount",
                                Q_RETURN_ARG(QObject*, root),
                                Q_ARG(QString, address),
                                Q_ARG(QString, user),
                                Q_ARG(QString, password));

      if (auto* account = qobject_cast<ServiceRoot*>(root); account != nullptr) {
        m_fetchAfterSync = true;
        qApp->feedReader()->feedsModel()->addServiceAccount(account, true);
        return {};
      }
    }
    catch (...) {
      return errorText(std::current_exception());
    }
  }

  return tr("The Nextcloud News module cannot be found.");
}

QVariantList Front::services() const {
  // The most common choices first, any other service of the engine after them.
  static const QStringList order = {QStringLiteral("std-rss"), QStringLiteral("nextcloud"), QStringLiteral("greader"),
                                    QStringLiteral("tt-rss"),  QStringLiteral("feedly"),    QStringLiteral("gmail"),
                                    QStringLiteral("gcalendar"), QStringLiteral("xmpp")};
  auto rank = [](const ServiceEntryPoint* service) {
    const auto pos = order.indexOf(service->code());
    return pos < 0 ? order.size() : pos;
  };
  QList<ServiceEntryPoint*> points = qApp->feedReader()->feedServices();
  QVariantList list;

  std::stable_sort(points.begin(), points.end(), [&rank](const ServiceEntryPoint* a, const ServiceEntryPoint* b) {
    return rank(a) < rank(b);
  });

  for (const ServiceEntryPoint* service : std::as_const(points)) {
    list << QVariantMap{{"code", service->code()},
                        {"name", service->name()},
                        {"description", service->description().section(QLatin1Char('\n'), 0, 0)}};
  }

  return list;
}

void Front::addAccount(const QString& code) {
  // The dialog of the service runs its own event loop: leave the click handler first.
  QTimer::singleShot(0, this, [this, code]() {
    createAccount(code);
  });
}

void Front::createAccount(const QString& code) {
  for (ServiceEntryPoint* service : qApp->feedReader()->feedServices()) {
    if (service->code() != code) {
      continue;
    }

    try {
      if (ServiceRoot* root = service->createNewRoot(); root != nullptr) {
        m_fetchAfterSync = root->isSyncable();
        qApp->feedReader()->feedsModel()->addServiceAccount(root, true);
        if (!root->isSyncable()) {
          suggestDiscovery();
        }
      }
    }
    catch (...) {
      emit notify(errorText(std::current_exception()), false);
    }
    return;
  }
}

bool Front::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::DevicePixelRatioChange && watched == m_window) {
    // Once the window itself has handled it.
    QMetaObject::invokeMethod(this, &Front::pixelRatioChanged, Qt::QueuedConnection);
  }

  // Dialogs of the engine belong to its hidden window: attach them to the visible one.
  if (event->type() == QEvent::Show && watched->isWidgetType()) {
    if (auto* dialog = qobject_cast<QDialog*>(watched);
        dialog != nullptr && dialog->windowHandle() != nullptr && !qApp->mainForm()->isVisible()) {
      dialog->windowHandle()->setTransientParent(m_window);
    }
  }

  return QObject::eventFilter(watched, event);
}

void Front::suggestDiscovery() {
  bool can_add = false;

  for (const ServiceRoot* root : qApp->feedReader()->feedsModel()->serviceRoots()) {
    if (!root->getSubTreeFeeds().isEmpty()) {
      return;
    }
    can_add = can_add || root->supportsFeedAdding();
  }
  if (can_add) {
    emit discoverSuggested();
  }
}

ServiceRoot* Front::folderAccount() const {
  // Account of the current selection, or else the first one where folders can be created.
  const RootItem* item = m_sidebar->itemForKey(m_selectedKey);

  if (item != nullptr && item->account() != nullptr && (item->account()->supportsCategoryAdding() || organizes(item))) {
    return item->account();
  }
  for (ServiceRoot* root : qApp->feedReader()->feedsModel()->serviceRoots()) {
    if (root->supportsCategoryAdding() || organizes(root)) {
      return root;
    }
  }

  return nullptr;
}

bool Front::canAddFolder() const {
  return folderAccount() != nullptr;
}

void Front::addFolder() {
  if (ServiceRoot* root = folderAccount(); root != nullptr) {
    if (!root->supportsCategoryAdding()) {
      if (!qApp->feedUpdateLock()->tryLock()) {
        emit notify(tr("A refresh is in progress, try again in a moment"), false);
        return;
      }

      QString error;
      const RootItem* folder = createFolder(root, error);

      qApp->feedUpdateLock()->unlock();
      m_sidebar->rebuild();
      if (folder == nullptr) {
        emit notify(tr("Cannot add the folder: %1").arg(error), false);
      }
      else {
        emit folderCreated(SidebarModel::keyOf(folder), folder->title());
      }
      return;
    }

    RootItem* item = m_sidebar->itemForKey(m_selectedKey);
    root->addNewCategory(item != nullptr && item->account() == root ? item : root);
    m_sidebar->scheduleRebuild();
  }
}

bool Front::canEdit(const QString& key) const {
  const RootItem* item = m_sidebar->itemForKey(key);
  return item != nullptr && item->canBeEdited();
}

bool Front::canRemove(const QString& key) const {
  const RootItem* item = m_sidebar->itemForKey(key);
  return item != nullptr && item->canBeDeleted();
}

QVariantList Front::folders() const {
  QVariantList list;
  const auto roots = qApp->feedReader()->feedsModel()->serviceRoots();

  for (ServiceRoot* root : roots) {
    if (!root->supportsFeedAdding()) {
      continue;
    }

    list << QVariantMap{{"key", SidebarModel::keyOf(root)},
                        {"title", roots.size() > 1 ? root->title() : tr("No folder")}};
    for (Category* category : root->getSubTreeCategories()) {
      list << QVariantMap{{"key", SidebarModel::keyOf(category)}, {"title", category->title()}};
    }
  }

  return list;
}

QString Front::addFeed(const QString& url, const QString& folder_key) {
  RootItem* parent = m_sidebar->itemForKey(folder_key);
  QString address = url.trimmed();

  if (parent == nullptr) {
    return tr("Choose a folder.");
  }
  if (!address.contains(QLatin1String("://"))) {
    address.prepend(QLatin1String("https://"));
  }

  ServiceRoot* root = parent->account();

  if (root->metaObject()->indexOfMethod("addFeedDirectly(QString,int)") < 0) {
    // Other services use the dialog of the engine.
    root->addNewFeed(parent, address);
    return {};
  }

  if (!qApp->feedUpdateLock()->tryLock()) {
    return tr("A refresh is in progress, try again in a moment");
  }

  QString error;
  const int folder = parent->kind() == RootItem::Kind::Category ? parent->customNumericId() : 0;
  QMetaObject::invokeMethod(root,
                            "addFeedDirectly",
                            Q_RETURN_ARG(QString, error),
                            Q_ARG(QString, address),
                            Q_ARG(int, folder));
  qApp->feedUpdateLock()->unlock();

  if (error.isEmpty()) {
    m_fetchAfterSync = true;
    root->requestSyncIn();
    emit notify(tr("Subscription added"), false);
  }

  return error;
}

void Front::removeItem(const QString& key) {
  RootItem* item = m_sidebar->itemForKey(key);

  if (item == nullptr || !item->canBeDeleted()) {
    emit notify(tr("This item cannot be removed"), false);
    return;
  }
  if (!qApp->feedUpdateLock()->tryLock()) {
    emit notify(tr("A refresh is in progress, try again in a moment"), false);
    return;
  }

  // The list must not keep articles of an item that is going away.
  m_articles->load(nullptr);

  try {
    item->deleteItem();
  }
  catch (...) {
    emit notify(tr("Cannot remove: %1").arg(errorText(std::current_exception())), false);
  }

  qApp->feedUpdateLock()->unlock();
  m_sidebar->rebuild();
  reload();
}

void Front::editItem(const QString& key) {
  RootItem* item = m_sidebar->itemForKey(key);

  if (item == nullptr) {
    return;
  }
  if (!qApp->feedUpdateLock()->tryLock()) {
    emit notify(tr("A refresh is in progress, try again in a moment"), false);
    return;
  }

  item->account()->editItems({item});
  qApp->feedUpdateLock()->unlock();
  m_sidebar->scheduleRebuild();
}

// ---- Settings

int Front::autoUpdateMinutes() const {
  return qApp->settings()->value(GROUP(Feeds), SETTING(Feeds::AutoUpdateEnabled)).toBool()
           ? qApp->settings()->value(GROUP(Feeds), SETTING(Feeds::AutoUpdateInterval)).toInt() / 60
           : 0;
}

void Front::setAutoUpdateMinutes(int minutes) {
  qApp->settings()->setValue(GROUP(Feeds), Feeds::AutoUpdateEnabled, minutes > 0);
  if (minutes > 0) {
    qApp->settings()->setValue(GROUP(Feeds), Feeds::AutoUpdateInterval, minutes * 60);
  }
  qApp->feedReader()->updateAutoUpdateStatus();
  emit engineSettingsChanged();
}

bool Front::notifications() const {
  return qApp->settings()->value(GROUP(GUI), SETTING(GUI::EnableNotifications)).toBool();
}

void Front::setNotifications(bool enabled) {
  qApp->settings()->setValue(GROUP(GUI), GUI::EnableNotifications, enabled);
  emit engineSettingsChanged();
}

bool Front::hidesOnClose() const {
  return m_prefs->value(QStringLiteral("background")).toBool();
}

bool Front::updateOnStartup() const {
  return qApp->settings()->value(GROUP(Feeds), SETTING(Feeds::FeedsUpdateOnStartup)).toBool();
}

void Front::setUpdateOnStartup(bool enabled) {
  qApp->settings()->setValue(GROUP(Feeds), Feeds::FeedsUpdateOnStartup, enabled);
  emit engineSettingsChanged();
}

QString Front::language() const {
  return qApp->settings()->contains(GROUP(General), General::Language)
           ? qApp->settings()->value(GROUP(General), SETTING(General::Language)).toString()
           : QString();
}

void Front::setLanguage(const QString& code) {
  if (code.isEmpty()) {
    qApp->settings()->remove(GROUP(General), General::Language);
  }
  else {
    qApp->settings()->setValue(GROUP(General), General::Language, code);
  }
  emit engineSettingsChanged();
}

QVariantList Front::languages() const {
  QVariantList list;

  for (const Language& language : qApp->localization()->installedLanguages()) {
    const QLocale locale(language.m_code);
    QString name = locale.nativeLanguageName();

    if (!name.isEmpty()) {
      name[0] = name.at(0).toUpper();
    }
    if (language.m_code.contains(QLatin1Char('_')) && !name.contains(QLatin1Char('('))) {
      name += QStringLiteral(" (%1)").arg(locale.nativeTerritoryName());
    }
    list << QVariantMap{{"code", language.m_code}, {"name", name}};
  }

  return list;
}

void Front::showEngineSettings() {
  qApp->mainForm()->showSettings();
  emit engineSettingsChanged();
}

void Front::showClassicWindow() {
  qApp->mainForm()->show();
  qApp->mainForm()->raise();
  qApp->mainForm()->activateWindow();
}

void Front::quit() {
  QCoreApplication::quit();
}
