// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#include "notifier.h"

#include <librssguard/core/feeddownloader.h>
#include <librssguard/core/feedsmodel.h>
#include <librssguard/definitions/definitions.h>
#include <librssguard/gui/guiaction.h>
#include <librssguard/miscellaneous/application.h>
#include <librssguard/miscellaneous/feedreader.h>
#include <librssguard/miscellaneous/guinotificationcoordinator.h>
#include <librssguard/miscellaneous/notificationfactory.h>
#include <librssguard/miscellaneous/settings.h>
#include <librssguard/miscellaneous/settingskeys.h>
#include <librssguard/services/abstract/feed.h>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QMenu>
#include <QPalette>
#include <QQmlPropertyMap>
#include <QStandardPaths>
#include <QSystemTrayIcon>

#include <algorithm>

namespace {
  const QString SERVICE = QStringLiteral("org.freedesktop.Notifications");
  const QString OBJECT = QStringLiteral("/org/freedesktop/Notifications");
  const QString ICON_NAME = QStringLiteral(APP_REVERSE_NAME "-symbolic");
  constexpr int MAX_LINES = 4;

  // "auto" lets Plasma draw the icon with the colors of its panel.
  QIcon trayImage(const QString& color) {
    if (color == QLatin1String("auto") && QIcon::hasThemeIcon(ICON_NAME)) {
      return QIcon::fromTheme(ICON_NAME);
    }

    const bool white = color == QLatin1String("white") ||
                       (color == QLatin1String("auto") && QGuiApplication::palette().window().color().lightness() < 128);
    const QIcon drawing(white ? QStringLiteral(":/graphics/kazette-white.svg")
                              : QStringLiteral(":/graphics/kazette-black.svg"));
    QIcon icon;

    // Fixed images: the panel must not recolor them.
    for (const int side : {16, 22, 24, 32, 44, 48, 64}) {
      icon.addPixmap(drawing.pixmap(QSize(side, side), 1.0));
    }
    return icon;
  }
} // namespace

Notifier::Notifier(QQmlPropertyMap* prefs, QObject* parent) : QObject(parent), m_prefs(prefs) {
  auto* reader = qApp->feedReader();

  connect(reader, &FeedReader::feedUpdatesFinished, this, &Notifier::onFeedsUpdated);
  // Everything was read, maybe on another device: nothing new anymore.
  connect(reader->feedsModel(), &FeedsModel::messageCountsChanged, this, [this](int unread) {
    m_unread = unread;
    if (unread == 0) {
      m_news = 0;
    }
    updateIcon();
  });
  connect(m_prefs, &QQmlPropertyMap::valueChanged, this, [this](const QString& key) {
    if (key == QLatin1String("trayMode") || key == QLatin1String("trayColor")) {
      if (m_icon != nullptr) {
        m_icon->setIcon(trayImage(m_prefs->value(QStringLiteral("trayColor")).toString()));
      }
      updateIcon();
    }
  });

  QDBusConnection bus = QDBusConnection::sessionBus();

  bus.connect(SERVICE, OBJECT, SERVICE, QStringLiteral("ActionInvoked"), this, SLOT(onActionInvoked(uint, QString)));
  bus.connect(SERVICE, OBJECT, SERVICE, QStringLiteral("ActivationToken"), this, SLOT(onActivationToken(uint, QString)));

  // Other messages of the engine: sign-in problems, results of its tools...
  qApp->guiNotifications()->setHandler([this](const Notification& notification,
                                              const GuiMessage& message,
                                              const QList<GuiAction>& actions) {
    const bool sign_in = notification.event() == Notification::Event::LoginFailure ||
                         notification.event() == Notification::Event::ArticlesFetchingError;

    if (notification.event() == Notification::Event::NewUnreadArticlesFetched) {
      return true;
    }
    if (!sign_in && inUse()) {
      emit messageReceived(message.m_message.simplified().isEmpty() ? message.m_title : message.m_message.simplified());
      return true;
    }
    if (!sign_in && message.m_type != QSystemTrayIcon::MessageIcon::Critical) {
      // Nobody is there to read it, and nothing is expected from the user.
      return true;
    }
    if (!notification.balloonEnabled() ||
        !popup(message.m_title.simplified().isEmpty() ? QStringLiteral(APP_NAME) : message.m_title,
               message.m_message.toHtmlEscaped())) {
      return false;
    }

    const auto action = std::find_if(actions.cbegin(), actions.cend(), [](const GuiAction& candidate) {
      return candidate.isCallable();
    });

    if (action != actions.cend()) {
      m_popupAction = [this, chosen = *action]() {
        chosen.invokeQueued(this);
      };
    }
    return true;
  });
}

Notifier::~Notifier() {
  qApp->guiNotifications()->setHandler(nullptr);
  delete m_menu;
}

void Notifier::setWindow(QQuickWindow* window) {
  m_window = window;
  qApp->feedReader()->feedsModel()->notifyWithCounts();
  connect(window, &QWindow::activeChanged, this, [this]() {
    if (inUse()) {
      clearNews();
      closePopup();
    }
  });
}

// ---- Settings, shared with the classic window of the engine

Notification Notifier::saved(Notification::Event event) const {
  for (const Notification& notification : qApp->notifications()->allNotifications()) {
    if (notification.event() == event) {
      return notification;
    }
  }
  return Notification(event, false, false, false);
}

void Notifier::save(const Notification& notification) {
  QList<Notification> all = qApp->notifications()->allNotifications();

  all.removeIf([&notification](const Notification& other) {
    return other.event() == notification.event();
  });
  all << notification;
  qApp->notifications()->save(all, qApp->settings());
  emit changed();
}

bool Notifier::articles() const {
  return saved(Notification::Event::NewUnreadArticlesFetched).balloonEnabled();
}

void Notifier::setArticles(bool enabled) {
  const Notification old = saved(Notification::Event::NewUnreadArticlesFetched);

  save(Notification(old.event(), enabled, old.dialogEnabled(), old.soundEnabled(), old.soundPath(), old.volume()));
}

bool Notifier::problems() const {
  return saved(Notification::Event::LoginFailure).balloonEnabled();
}

void Notifier::setProblems(bool enabled) {
  for (const auto event : {Notification::Event::LoginFailure, Notification::Event::ArticlesFetchingError}) {
    const Notification old = saved(event);

    save(Notification(event, enabled, old.dialogEnabled(), old.soundEnabled(), old.soundPath(), old.volume()));
  }
}

bool Notifier::sound() const {
  return saved(Notification::Event::NewUnreadArticlesFetched).soundEnabled();
}

void Notifier::setSound(bool enabled) {
  Notification notification = saved(Notification::Event::NewUnreadArticlesFetched);

  notification.setSoundEnabled(enabled);
  if (enabled && notification.soundPath().isEmpty()) {
    notification.setSoundPath(QStringLiteral(SOUNDS_BUILTIN_DIRECTORY "/notify.wav"));
  }
  save(notification);
}

QString Notifier::soundPath() const {
  return saved(Notification::Event::NewUnreadArticlesFetched).soundPath();
}

void Notifier::setSoundPath(const QString& path) {
  Notification notification = saved(Notification::Event::NewUnreadArticlesFetched);

  notification.setSoundPath(path);
  save(notification);
}

int Notifier::volume() const {
  return saved(Notification::Event::NewUnreadArticlesFetched).volume();
}

void Notifier::setVolume(int volume) {
  Notification notification = saved(Notification::Event::NewUnreadArticlesFetched);

  notification.setVolume(std::clamp(volume, 0, 100));
  save(notification);
}

QVariantList Notifier::sounds() const {
  const QList<QPair<QString, QString>> builtin = {{QStringLiteral("notify"), tr("Notification")},
                                                  {QStringLiteral("doorbell"), tr("Doorbell")},
                                                  {QStringLiteral("goodresult"), tr("Success")},
                                                  {QStringLiteral("boing"), tr("Boing")},
                                                  {QStringLiteral("fanfare"), tr("Fanfare")},
                                                  {QStringLiteral("fanfare2"), tr("Short fanfare")},
                                                  {QStringLiteral("rooster"), tr("Rooster")},
                                                  {QStringLiteral("sheep"), tr("Sheep")},
                                                  {QStringLiteral("error"), tr("Alert")}};
  QVariantList list;

  for (const auto& [file, name] : builtin) {
    list << QVariantMap{{"path", QString(QStringLiteral(SOUNDS_BUILTIN_DIRECTORY "/") + file + QStringLiteral(".wav"))},
                        {"name", name}};
  }
  if (const QString path = soundPath(); !path.isEmpty() && !path.startsWith(QLatin1Char(':'))) {
    list << QVariantMap{{"path", path}, {"name", QFileInfo(path).fileName()}};
  }
  return list;
}

void Notifier::chooseSound() {
  const QString current = soundPath();
  auto* dialog = new QFileDialog(nullptr,
                                 tr("Choose a sound"),
                                 current.isEmpty() || current.startsWith(QLatin1Char(':'))
                                   ? QStandardPaths::writableLocation(QStandardPaths::MusicLocation)
                                   : QFileInfo(current).path(),
                                 tr("Sounds") + QStringLiteral(" (*.wav *.ogg *.oga *.opus *.mp3 *.flac *.m4a)"));

  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setFileMode(QFileDialog::ExistingFile);
  connect(dialog, &QFileDialog::fileSelected, this, [this](const QString& file) {
    setSoundPath(file);
    playSound();
  });
  dialog->open();
}

void Notifier::playSound() {
  saved(Notification::Event::NewUnreadArticlesFetched).playSound(qApp);
}

void Notifier::test() {
  if (sound()) {
    playSound();
  }
  popup(tr("%n new articles", nullptr, 3), tr("This is what a notification looks like."));
}

// ---- New articles

bool Notifier::inUse() const {
  // Any window of Kazette counts, such as the one with the suggested feeds.
  return m_window != nullptr && m_window->isVisible() && QGuiApplication::focusWindow() != nullptr;
}

void Notifier::onFeedsUpdated(const FeedDownloadResults& results) {
  QList<QPair<QString, QStringList>> news;
  int count = 0;

  for (auto it = results.updatedFeeds().cbegin(); it != results.updatedFeeds().cend(); ++it) {
    if (it.key()->isQuiet() || it.value().isEmpty()) {
      continue;
    }

    QStringList titles;

    for (const Message& message : it.value()) {
      titles << message.m_title.simplified();
    }
    count += int(titles.size());
    news << qMakePair(it.key()->title(), titles);
  }

  if (count == 0 || inUse()) {
    return;
  }

  m_news += count;
  updateIcon();

  if (!qApp->notifications()->areNotificationsEnabled()) {
    return;
  }
  if (sound()) {
    playSound();
  }
  if (!articles()) {
    return;
  }

  // One title of each feed first, then the following ones.
  std::sort(news.begin(), news.end());

  QStringList lines;
  int rank = 0;

  for (bool found = true; found && lines.size() < MAX_LINES; ++rank) {
    found = false;
    for (const auto& [feed, titles] : std::as_const(news)) {
      if (rank < titles.size() && lines.size() < MAX_LINES) {
        lines << QStringLiteral("<b>%1</b> %2").arg(feed.toHtmlEscaped(), titles.at(rank).toHtmlEscaped());
        found = true;
      }
    }
  }
  popup(tr("%n new articles", nullptr, m_news), lines.join(QLatin1Char('\n')));
}

void Notifier::clearNews() {
  m_news = 0;
  updateIcon();
}

// ---- Desktop notification

bool Notifier::popup(const QString& title, const QString& text) {
  QDBusMessage call = QDBusMessage::createMethodCall(SERVICE, OBJECT, SERVICE, QStringLiteral("Notify"));
  const QVariantMap hints = {{QStringLiteral("desktop-entry"), QStringLiteral(APP_REVERSE_NAME)},
                             // Kazette plays its own sound, or none.
                             {QStringLiteral("suppress-sound"), true}};

  call << QStringLiteral(APP_NAME) << m_popupId << QStringLiteral(APP_REVERSE_NAME) << title << text
       << QStringList{QStringLiteral("default"), tr("Open")} << hints << -1;

  m_popupAction = nullptr;

  const QDBusReply<uint> reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 1500);

  if (reply.isValid()) {
    m_popupId = reply.value();
  }
  return reply.isValid();
}

void Notifier::closePopup() {
  if (m_popupId != 0) {
    QDBusMessage call = QDBusMessage::createMethodCall(SERVICE, OBJECT, SERVICE, QStringLiteral("CloseNotification"));

    call << m_popupId;
    QDBusConnection::sessionBus().call(call, QDBus::NoBlock);
    m_popupId = 0;
  }
}

void Notifier::onActivationToken(uint id, const QString& token) {
  if (id == m_popupId && id != 0) {
    // Without it, Wayland does not let the window come to the front.
    qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
  }
}

void Notifier::onActionInvoked(uint id, const QString& action) {
  Q_UNUSED(action)
  if (id == m_popupId && id != 0) {
    const auto chosen = std::exchange(m_popupAction, nullptr);

    m_popupId = 0;
    raiseWindow();
    if (chosen) {
      chosen();
    }
  }
}

void Notifier::raiseWindow() {
  if (m_window != nullptr) {
    if (m_window->windowStates().testFlag(Qt::WindowMinimized)) {
      m_window->setWindowStates(m_window->windowStates() & ~Qt::WindowMinimized);
    }
    m_window->setVisible(true);
    m_window->raise();
    m_window->requestActivate();
  }
  clearNews();
}

// ---- Tray icon, there only when something is new

bool Notifier::iconVisible() const {
  return m_icon != nullptr && m_icon->isVisible();
}

void Notifier::updateIcon() {
  const QString mode = m_prefs->value(QStringLiteral("trayMode")).toString();
  const int count = mode == QLatin1String("new") ? m_news : mode == QLatin1String("unread") ? m_unread : 0;
  const bool wanted = count > 0;

  if (wanted == iconVisible() && !wanted) {
    return;
  }

  if (wanted && m_icon == nullptr) {
    m_menu = new QMenu();
    m_menu->addAction(tr("Open Kazette"), this, &Notifier::raiseWindow);
    m_menu->addAction(tr("Refresh"), this, &Notifier::refreshRequested);
    m_menu->addSeparator();
    m_menu->addAction(tr("Quit"), this, &Notifier::quitRequested);

    m_icon = new QSystemTrayIcon(this);
    m_icon->setIcon(trayImage(m_prefs->value(QStringLiteral("trayColor")).toString()));
    m_icon->setContextMenu(m_menu);
    connect(m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
      if (reason != QSystemTrayIcon::Context) {
        raiseWindow();
      }
    });
  }
  if (wanted) {
    m_icon->setToolTip(QStringLiteral(APP_NAME " — ") +
                       (mode == QLatin1String("new") ? tr("%n new articles", nullptr, count) : tr("%n unread", nullptr, count)));
  }
  m_icon->setVisible(wanted);
  emit iconVisibleChanged();
}
