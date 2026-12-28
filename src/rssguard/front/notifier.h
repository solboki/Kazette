// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#ifndef NOTIFIER_H
#define NOTIFIER_H

#include <librssguard/miscellaneous/notification.h>

#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QVariantList>

#include <functional>

class FeedDownloadResults;
class QMenu;
class QQmlPropertyMap;
class QSystemTrayIcon;

// Tells about new articles while the window is not in use: desktop notification, sound and tray icon.
class Notifier : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool articles READ articles WRITE setArticles NOTIFY changed)
    Q_PROPERTY(bool problems READ problems WRITE setProblems NOTIFY changed)
    Q_PROPERTY(bool sound READ sound WRITE setSound NOTIFY changed)
    Q_PROPERTY(QString soundPath READ soundPath WRITE setSoundPath NOTIFY changed)
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY changed)
    Q_PROPERTY(bool iconVisible READ iconVisible NOTIFY iconVisibleChanged)

  public:
    explicit Notifier(QQmlPropertyMap* prefs, QObject* parent = nullptr);
    ~Notifier() override;

    void setWindow(QQuickWindow* window);

    bool articles() const;
    void setArticles(bool enabled);
    bool problems() const;
    void setProblems(bool enabled);
    bool sound() const;
    void setSound(bool enabled);
    QString soundPath() const;
    void setSoundPath(const QString& path);
    int volume() const;
    void setVolume(int volume);
    bool iconVisible() const;

    // Built-in sounds, then the one chosen by the user if there is one.
    Q_INVOKABLE QVariantList sounds() const;
    Q_INVOKABLE void chooseSound();
    Q_INVOKABLE void playSound();
    Q_INVOKABLE void test();
    Q_INVOKABLE void raiseWindow();

  signals:
    void changed();
    void iconVisibleChanged();
    void refreshRequested();
    void quitRequested();
    // Short message for the window itself.
    void messageReceived(const QString& text);

  private slots:
    void onActionInvoked(uint id, const QString& action);
    void onActivationToken(uint id, const QString& token);

  private:
    Notification saved(Notification::Event event) const;
    void save(const Notification& notification);
    void onFeedsUpdated(const FeedDownloadResults& results);
    bool inUse() const;
    bool popup(const QString& title, const QString& text);
    void closePopup();
    void updateIcon();
    void clearNews();

    QQmlPropertyMap* m_prefs;
    QPointer<QQuickWindow> m_window;
    QSystemTrayIcon* m_icon = nullptr;
    QMenu* m_menu = nullptr;
    int m_news = 0;
    int m_unread = 0;
    uint m_popupId = 0;
    std::function<void()> m_popupAction;
};

#endif
