// For license of this file, see <project-root-folder>/LICENSE.md.

#ifndef NEXTCLOUDSERVICEROOT_H
#define NEXTCLOUDSERVICEROOT_H

#include <librssguard/services/abstract/cacheforserviceroot.h>
#include <librssguard/services/abstract/serviceroot.h>

#include <QMap>

class NextcloudNetworkFactory;
class Mutex;

class NextcloudServiceRoot : public ServiceRoot, public CacheForServiceRoot {
    Q_OBJECT

  public:
    explicit NextcloudServiceRoot(RootItem* parent = nullptr);
    virtual ~NextcloudServiceRoot();

    virtual bool isSyncable() const;
    virtual bool canBeEdited() const;
    virtual void editItems(const QList<RootItem*>& items);
    virtual FormAccountDetails* accountSetupDialog() const;
    virtual bool supportsFeedAdding() const;
    virtual bool supportsCategoryAdding() const;
    virtual void start(bool freshly_activated);
    virtual QString code() const;
    virtual bool saveAllCachedData();
    virtual QVariantHash customDatabaseData() const;
    virtual void setCustomDatabaseData(const QVariantHash& data);
    virtual QList<Message> obtainNewMessages(Feed* feed,
                                             const QHash<ServiceRoot::BagOfMessages, QStringList>& stated_messages,
                                             const QHash<QString, QStringList>& tagged_messages);

    NextcloudNetworkFactory* network() const;

    // Kazette: subscription without the dialog. Returns error text or empty string.
    Q_INVOKABLE QString addFeedDirectly(const QString& url, int folder_id);

    // Kazette: organization of feeds. Folders are given by item, the account itself being the top level.
    // Return an error text or an empty string.
    Q_INVOKABLE QString moveFeed(RootItem* feed, RootItem* folder);
    Q_INVOKABLE QString createFolder(const QString& title, RootItem* parent);
    Q_INVOKABLE QString renameFolder(RootItem* folder, const QString& title);
    Q_INVOKABLE QString removeEmptyFolder(RootItem* folder);

  public slots:
    virtual void addNewFeed(RootItem* selected_item, const QString& url);
    virtual void requestSyncIn();

  private:
    RootItem* obtainNewTreeForSyncIn() const;
    void updateTitle();

  private:
    NextcloudNetworkFactory* m_network;
};

#endif // NEXTCLOUDSERVICEROOT_H
