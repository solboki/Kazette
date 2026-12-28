// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#include "discovery.h"

#include "sidebarmodel.h"

#include <librssguard/core/feedsmodel.h>
#include <librssguard/miscellaneous/application.h>
#include <librssguard/miscellaneous/feedreader.h>
#include <librssguard/miscellaneous/localization.h>
#include <librssguard/miscellaneous/mutex.h>
#include <librssguard/services/abstract/category.h>
#include <librssguard/services/abstract/feed.h>
#include <librssguard/services/abstract/serviceroot.h>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QUrl>

#include <algorithm>

namespace {
  // Same feed whatever the scheme, "www." or the final slash.
  QString simple(const QString& url) {
    QString text = url.trimmed().toLower();

    text = text.mid(text.indexOf(QLatin1String("://")) < 0 ? 0 : text.indexOf(QLatin1String("://")) + 3);
    if (text.startsWith(QLatin1String("www."))) {
      text = text.mid(4);
    }
    while (text.endsWith(QLatin1Char('/'))) {
      text.chop(1);
    }
    return text;
  }

  QSet<QString> subscribed() {
    QSet<QString> urls;

    for (const ServiceRoot* root : qApp->feedReader()->feedsModel()->serviceRoots()) {
      for (const Feed* feed : root->getSubTreeFeeds()) {
        urls << simple(feed->source());
      }
    }
    return urls;
  }
} // namespace

Discovery::Discovery(SidebarModel* sidebar, QObject* parent) : QObject(parent), m_sidebar(sidebar) {
  QFile file(QStringLiteral(":/kazette-discover/feeds.json"));

  if (file.open(QIODevice::ReadOnly)) {
    m_catalogue = QJsonDocument::fromJson(file.readAll()).object();
  }
  m_timer.setSingleShot(true);
  connect(&m_timer, &QTimer::timeout, this, &Discovery::next);
}

QVariantList Discovery::languages() const {
  QVariantList list;

  for (const QString& code : m_catalogue.keys()) {
    const QLocale locale(code);
    QString name = locale.nativeLanguageName();

    if (code.contains(QLatin1Char('_')) || code == QLatin1String("pt")) {
      name += QStringLiteral(" (%1)").arg(locale.nativeTerritoryName());
    }
    if (code == QLatin1String("en")) {
      name = QStringLiteral("English");
    }
    if (!name.isEmpty()) {
      name[0] = name.at(0).toUpper();
    }
    list << QVariantMap{{"code", code}, {"name", name}};
  }
  std::sort(list.begin(), list.end(), [](const QVariant& a, const QVariant& b) {
    return QString::localeAwareCompare(a.toMap().value(QStringLiteral("name")).toString(),
                                       b.toMap().value(QStringLiteral("name")).toString()) < 0;
  });
  return list;
}

QString Discovery::defaultLanguage() const {
  const QString full = qApp->localization()->loadedLanguage();
  const QString code = full.section(QLatin1Char('_'), 0, 0);

  return m_catalogue.contains(full) ? full : m_catalogue.contains(code) ? code : QStringLiteral("en");
}

QVariantList Discovery::interests() const {
  const QList<QPair<QString, QString>> all = {{QStringLiteral("news"), tr("News")},
                                              {QStringLiteral("tech"), tr("Technology")},
                                              {QStringLiteral("linux"), tr("Linux and free software")},
                                              {QStringLiteral("science"), tr("Science")},
                                              {QStringLiteral("nature"), tr("Environment")},
                                              {QStringLiteral("economy"), tr("Economy")},
                                              {QStringLiteral("culture"), tr("Culture")},
                                              {QStringLiteral("sport"), tr("Sports")},
                                              {QStringLiteral("games"), tr("Video games")},
                                              {QStringLiteral("food"), tr("Cooking")},
                                              {QStringLiteral("health"), tr("Health")},
                                              {QStringLiteral("photo"), tr("Photography and design")}};
  QVariantList list;

  for (const auto& [code, name] : all) {
    list << QVariantMap{{"code", code}, {"name", name}};
  }
  return list;
}

QVariantList Discovery::sections(const QString& language, const QStringList& interests) const {
  const QJsonObject topics = m_catalogue.value(language).toObject();
  QVariantList list;

  for (const QVariant& interest : this->interests()) {
    const QString code = interest.toMap().value(QStringLiteral("code")).toString();
    QVariantList feeds;

    if (!interests.isEmpty() && !interests.contains(code)) {
      continue;
    }
    for (const QJsonValue& feed : topics.value(code).toArray()) {
      const QString url = feed.toArray().at(1).toString();
      QString host = QUrl(url).host();

      if (host.startsWith(QLatin1String("www."))) {
        host = host.mid(4);
      }
      feeds << QVariantMap{{"title", feed.toArray().at(0).toString()}, {"url", url}, {"host", host}};
    }
    if (!feeds.isEmpty()) {
      list << QVariantMap{{"name", interest.toMap().value(QStringLiteral("name"))}, {"feeds", feeds}};
    }
  }
  return list;
}

void Discovery::findSubscribed() {
  const QSet<QString> known = subscribed();
  QVariantMap states;

  for (const QJsonValue& topics : std::as_const(m_catalogue)) {
    for (const QJsonValue& feeds : topics.toObject()) {
      for (const QJsonValue& feed : feeds.toArray()) {
        if (const QString url = feed.toArray().at(1).toString(); known.contains(simple(url))) {
          states.insert(url, QStringLiteral("done"));
        }
      }
    }
  }
  for (const Request& request : std::as_const(m_queue)) {
    states.insert(request.url, QStringLiteral("waiting"));
  }
  m_states = states;
  emit statesChanged();
}

void Discovery::setState(const QString& url, const QString& state) {
  m_states.insert(url, state);
  emit statesChanged();
}

void Discovery::subscribe(const QString& url, const QString& title, const QString& folder_key) {
  const QString state = m_states.value(url).toString();

  if (state == QLatin1String("waiting") || state == QLatin1String("done")) {
    return;
  }
  m_queue << Request{url, title, folder_key};
  setState(url, QStringLiteral("waiting"));
  if (!m_working) {
    m_timer.start(0);
  }
}

void Discovery::next() {
  if (m_working) {
    return;
  }
  if (m_queue.isEmpty()) {
    finish();
    return;
  }

  // A refresh keeps the engine busy: subscriptions follow as soon as it is over.
  if (!qApp->feedUpdateLock()->tryLock()) {
    m_timer.start(500);
    return;
  }

  // The requests below run an event loop, more subscriptions may be asked meanwhile.
  m_working = true;

  const Request request = m_queue.takeFirst();
  const QString error = perform(request);

  m_working = false;
  qApp->feedUpdateLock()->unlock();
  setState(request.url, error.isEmpty() ? QStringLiteral("done") : error);
  // Leaves some time for the next click before new feeds are fetched together.
  m_timer.start(m_queue.isEmpty() ? 1500 : 0);
}

QString Discovery::perform(const Request& request) {
  RootItem* parent = m_sidebar->itemForKey(request.folder);
  ServiceRoot* root = parent != nullptr ? parent->account() : nullptr;

  if (root == nullptr) {
    return tr("Choose a folder.");
  }
  if (subscribed().contains(simple(request.url))) {
    return {};
  }

  const bool in_folder = parent->kind() == RootItem::Kind::Category;
  QString error;

  if (root->metaObject()->indexOfMethod("addKnownFeed(QString,QString,int)") >= 0) {
    QMetaObject::invokeMethod(root,
                              "addKnownFeed",
                              Q_RETURN_ARG(QString, error),
                              Q_ARG(QString, request.url),
                              Q_ARG(QString, request.title),
                              Q_ARG(int, in_folder ? parent->id() : 0));
    if (error.isEmpty()) {
      m_added << simple(request.url);
    }
    return error;
  }
  if (root->metaObject()->indexOfMethod("addFeedDirectly(QString,int)") >= 0) {
    QMetaObject::invokeMethod(root,
                              "addFeedDirectly",
                              Q_RETURN_ARG(QString, error),
                              Q_ARG(QString, request.url),
                              Q_ARG(int, in_folder ? parent->customNumericId() : 0));
    if (error.isEmpty() && !m_toSync.contains(root)) {
      m_toSync << root;
    }
    return error;
  }

  // Other services only know their own dialog, which needs the lock.
  qApp->feedUpdateLock()->unlock();
  root->addNewFeed(parent, request.url);
  qApp->feedUpdateLock()->tryLock();
  return subscribed().contains(simple(request.url)) ? QString() : tr("Not added");
}

void Discovery::finish() {
  QList<Feed*> feeds;

  for (const ServiceRoot* root : qApp->feedReader()->feedsModel()->serviceRoots()) {
    for (Feed* feed : root->getSubTreeFeeds()) {
      if (m_added.contains(simple(feed->source()))) {
        feeds << feed;
      }
    }
  }
  m_added.clear();
  if (!feeds.isEmpty()) {
    emit feedsAdded(feeds);
  }

  for (const auto& root : std::exchange(m_toSync, {})) {
    if (root != nullptr) {
      emit syncNeeded(root);
    }
  }
}
