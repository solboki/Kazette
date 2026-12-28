// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#ifndef DISCOVERY_H
#define DISCOVERY_H

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>

class Feed;
class ServiceRoot;
class SidebarModel;

// Suggested feeds, sorted by language and interest, and the subscriptions made from them.
class Discovery : public QObject {
    Q_OBJECT
    // Address of a feed -> "waiting", "done", or the reason why it failed.
    Q_PROPERTY(QVariantMap states READ states NOTIFY statesChanged)

  public:
    explicit Discovery(SidebarModel* sidebar, QObject* parent = nullptr);

    QVariantMap states() const { return m_states; }

    Q_INVOKABLE QVariantList languages() const;
    // Language of the interface when there are suggestions for it, or English.
    Q_INVOKABLE QString defaultLanguage() const;
    Q_INVOKABLE QVariantList interests() const;
    // Suggestions of a language, for the chosen interests or all of them.
    Q_INVOKABLE QVariantList sections(const QString& language, const QStringList& interests) const;
    Q_INVOKABLE void findSubscribed();
    Q_INVOKABLE void subscribe(const QString& url, const QString& title, const QString& folder_key);

  signals:
    void statesChanged();
    void feedsAdded(const QList<Feed*>& feeds);
    void syncNeeded(ServiceRoot* account);

  private:
    struct Request {
        QString url;
        QString title;
        QString folder;
    };

    void next();
    void finish();
    QString perform(const Request& request);
    void setState(const QString& url, const QString& state);

    SidebarModel* m_sidebar;
    QJsonObject m_catalogue;
    QVariantMap m_states;
    QList<Request> m_queue;
    QList<QPointer<ServiceRoot>> m_toSync;
    QStringList m_added;
    QTimer m_timer;
    bool m_working = false;
};

#endif
