// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#ifndef FRONT_H
#define FRONT_H

#include "articlehtml.h"

#include <librssguard/core/feedsmodel.h>
#include <librssguard/core/message.h>

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

class ArticleList;
class Discovery;
class FeedDownloadResults;
class Notifier;
class QQmlApplicationEngine;
class QQmlPropertyMap;
class QQuickWebEngineProfile;
class ReaderScheme;
class RootItem;
class ServiceRoot;
class SidebarModel;

// Everything the QML interface needs from the RSS Guard engine.
class Front : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject* sidebar READ sidebar CONSTANT)
    Q_PROPERTY(QObject* articles READ articles CONSTANT)
    Q_PROPERTY(QObject* prefs READ prefs CONSTANT)
    Q_PROPERTY(QObject* notifier READ notifier CONSTANT)
    Q_PROPERTY(QObject* discovery READ discovery CONSTANT)
    Q_PROPERTY(QVariantMap about READ about CONSTANT)
    Q_PROPERTY(QObject* readerProfile READ readerProfile CONSTANT)
    Q_PROPERTY(QObject* webProfile READ webProfile CONSTANT)
    Q_PROPERTY(bool hasAccounts READ hasAccounts NOTIFY accountsChanged)
    Q_PROPERTY(QString selectedKey READ selectedKey NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedTitle READ selectedTitle NOTIFY selectionTitleChanged)
    Q_PROPERTY(QVariantMap article READ article NOTIFY articleChanged)
    Q_PROPERTY(QUrl readerUrl READ readerUrl NOTIFY readerUrlChanged)
    Q_PROPERTY(QString readerStyle MEMBER m_readerStyle)
    // Real scale of the window. On Wayland, QML's Screen only knows the next whole number.
    Q_PROPERTY(double pixelRatio READ pixelRatio NOTIFY pixelRatioChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY progressChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(bool loadingFull READ loadingFull NOTIFY articleChanged)
    Q_PROPERTY(int autoUpdateMinutes READ autoUpdateMinutes WRITE setAutoUpdateMinutes NOTIFY engineSettingsChanged)
    Q_PROPERTY(bool notifications READ notifications WRITE setNotifications NOTIFY engineSettingsChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY engineSettingsChanged)
    Q_PROPERTY(bool updateOnStartup READ updateOnStartup WRITE setUpdateOnStartup NOTIFY engineSettingsChanged)

  public:
    explicit Front(QObject* parent = nullptr);
    ~Front() override;

    static void registerScheme();
    bool show();
    QQuickWindow* window() const { return m_window; }
    double pixelRatio() const { return m_window.isNull() ? 1.0 : m_window->devicePixelRatio(); }

    QObject* sidebar() const;
    QObject* articles() const;
    QObject* prefs() const;
    QObject* notifier() const;
    QObject* discovery() const;
    QVariantMap about() const;
    QObject* readerProfile() const;
    QObject* webProfile() const;
    bool hasAccounts() const;
    QString selectedKey() const { return m_selectedKey; }
    QString selectedTitle() const { return m_selectedTitle; }
    QVariantMap article() const { return m_article; }
    QUrl readerUrl() const { return m_readerUrl; }
    bool busy() const { return m_busy; }
    double progress() const { return m_progress; }
    bool loadingFull() const { return m_loadingFull; }
    int autoUpdateMinutes() const;
    void setAutoUpdateMinutes(int minutes);
    bool notifications() const;
    void setNotifications(bool enabled);

    // A second launch of Kazette brings the hidden window back.
    Q_INVOKABLE bool hidesOnClose() const;
    bool updateOnStartup() const;
    void setUpdateOnStartup(bool enabled);

    // Empty: same language as the system.
    QString language() const;
    void setLanguage(const QString& code);
    Q_INVOKABLE QVariantList languages() const;

    Q_INVOKABLE void select(const QString& key);
    Q_INVOKABLE void reload();
    Q_INVOKABLE void searchText(const QString& text);
    Q_INVOKABLE void openRow(int row);
    Q_INVOKABLE void closeArticle();
    Q_INVOKABLE void toggleRead(int id);
    Q_INVOKABLE void toggleStar(int id);
    Q_INVOKABLE void markListRead();
    Q_INVOKABLE void markItemRead(const QString& key);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void openExternally(const QString& url);
    Q_INVOKABLE void copy(const QString& text);
    Q_INVOKABLE void toggleFullText();
    Q_INVOKABLE void toggleAlwaysFullText();

    // Sites where the user signed in: their articles are always read in full, with that session.
    Q_INVOKABLE QString siteOf(const QString& url) const;
    Q_INVOKABLE void connectSite(const QString& url);
    Q_INVOKABLE void disconnectSite(const QString& site);
    Q_INVOKABLE void pageLoaded(int id, const QString& html);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshItem(const QString& key);
    Q_INVOKABLE void stopRefresh();
    Q_INVOKABLE void syncSubscriptions();

    Q_INVOKABLE QString connectNextcloud(const QString& url, const QString& user, const QString& password);
    Q_INVOKABLE QVariantList services() const;
    Q_INVOKABLE void addAccount(const QString& code);
    Q_INVOKABLE bool canAddFolder() const;
    Q_INVOKABLE void addFolder();
    Q_INVOKABLE bool canEdit(const QString& key) const;
    Q_INVOKABLE bool canRemove(const QString& key) const;
    Q_INVOKABLE QVariantList folders() const;
    Q_INVOKABLE QString addFeed(const QString& url, const QString& folder_key);
    Q_INVOKABLE void removeItem(const QString& key);

    // Feeds moved with the mouse. An empty target is the top level of the account.
    Q_INVOKABLE bool canMove(const QString& feed_key) const;
    // "folder" (goes into it), "group" (new folder with both feeds), "top" (leaves its folder) or nothing.
    Q_INVOKABLE QString dropEffect(const QString& feed_key, const QString& target_key) const;
    Q_INVOKABLE void dropFeed(const QString& feed_key, const QString& target_key);
    Q_INVOKABLE bool canRename(const QString& folder_key) const;
    Q_INVOKABLE QString renameFolder(const QString& folder_key, const QString& title);
    Q_INVOKABLE void editItem(const QString& key);
    Q_INVOKABLE void showEngineSettings();
    Q_INVOKABLE void showClassicWindow();
    Q_INVOKABLE void quit();

  signals:
    void accountsChanged();
    void pixelRatioChanged();
    // Its name can be chosen now.
    void folderCreated(const QString& key, const QString& title);
    void selectionChanged();
    void selectionTitleChanged();
    void listReloaded(int current_id);
    void articleChanged();
    void readerUrlChanged();
    void progressChanged();
    void engineSettingsChanged();
    void notify(const QString& text, bool can_undo);
    void pageWanted(int id, const QString& url);
    // The account has no feed yet.
    void discoverSuggested();

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    void createAccount(const QString& code);
    void suggestDiscovery();
    ServiceRoot* folderAccount() const;
    void setupPrefs();
    void loadSelected(int keep_id);
    void refreshArticleState();
    void render();
    void fetchFull();
    void extract(int id, const QUrl& url, const QString& html);
    bool isConnected(const QString& url) const;
    void setSites(QStringList sites);
    bool organizes(const RootItem* item) const;
    // Calls a method of the account that returns an error text.
    QString organize(RootItem* item, const char* method, RootItem* target);
    RootItem* createFolder(RootItem* parent, QString& error);
    void afterMove();
    QString pageFor(const CleanArticle& article) const;
    QString fullTextKey() const;
    void pushStates();
    void onDataChange(RootItem* item, FeedsModel::ExternalDataChange change);

    SidebarModel* m_sidebar;
    ArticleList* m_articles;
    QQmlPropertyMap* m_prefs;
    Notifier* m_notifier;
    Discovery* m_discovery;
    ReaderScheme* m_scheme;
    QQuickWebEngineProfile* m_readerProfile;
    QQuickWebEngineProfile* m_webProfile;
    QQmlApplicationEngine* m_engine = nullptr;
    QPointer<QQuickWindow> m_window;

    QString m_selectedKey;
    QString m_selectedTitle;
    Message m_message;
    int m_articleId = 0;
    QVariantMap m_article;
    QUrl m_readerUrl;
    QString m_readerStyle;
    int m_revision = 0;
    QHash<int, QString> m_fullTexts;
    QHash<int, QUrl> m_pages;
    bool m_showFull = false;
    bool m_loadingFull = false;
    QList<int> m_undoIds;
    // Feed and its former folder.
    QList<QPair<QString, QString>> m_undoMoves;
    QString m_undoFolder;
    bool m_busy = false;
    double m_progress = 0;
    bool m_fetchAfterSync = false;
    QTimer m_pushTimer;
};

#endif
