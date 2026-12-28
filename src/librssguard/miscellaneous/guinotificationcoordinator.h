// For license of this file, see <project-root-folder>/LICENSE.md.

#ifndef GUINOTIFICATIONCOORDINATOR_H
#define GUINOTIFICATIONCOORDINATOR_H

#include "miscellaneous/notification.h"

#include <QList>
#include <QObject>
#include <QPointer>

#include <functional>

class Application;
class Feed;
class FeedDownloadResults;
class TrayIcon;
class QWidget;
struct GuiAction;
struct GuiMessage;
struct GuiMessageDestination;

class GuiNotificationCoordinator : public QObject {
  public:
    explicit GuiNotificationCoordinator(Application* application);
    ~GuiNotificationCoordinator() override;

    // The interface may show notifications itself: returns true when it took care of the message.
    using Handler = std::function<bool(const Notification&, const GuiMessage&, const QList<GuiAction>&)>;
    void setHandler(const Handler& handler) {
      m_handler = handler;
    }

    TrayIcon* trayIcon();
    void setMainForm();
    void showTrayIcon();
    void deleteTrayIcon();
    void offerChanges();
    void offerPolls() const;
    void showGuiMessage(Notification::Event event,
                        const GuiMessage& message,
                        const GuiMessageDestination& destination,
                        const QList<GuiAction>& actions,
                        QWidget* parent);
    void showMessagesNumber(int unread_messages, bool any_feed_has_new_unread_messages);
    void onFeedUpdatesStarted();
    void onFeedUpdatesProgress(const Feed* feed, int current, int total);
    void onFeedUpdatesFinished(const FeedDownloadResults& results);

  private:
    Handler m_handler;

    void showGuiMessageCore(Notification::Event event,
                            const GuiMessage& message,
                            const GuiMessageDestination& destination,
                            const QList<GuiAction>& actions,
                            QWidget* parent);

  private:
    Application* m_application;
    QPointer<TrayIcon> m_trayIcon;
};

#endif // GUINOTIFICATIONCOORDINATOR_H
