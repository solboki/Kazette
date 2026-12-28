// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#ifndef ARTICLELIST_H
#define ARTICLELIST_H

#include "articlehtml.h"

#include <librssguard/core/messagesmodel.h>

#include <QPointer>
#include <QSet>
#include <QSortFilterProxyModel>

class SidebarModel;

// Articles of the selected item. Reads and writes go through the engine's own article model.
class ArticleList : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int unread READ unread NOTIFY countChanged)

  public:
    enum Role {
      IdRole = Qt::UserRole + 100,
      TitleRole,
      ExcerptRole,
      ImageRole,
      FeedTitleRole,
      FeedIconRole,
      AuthorRole,
      WhenRole,
      HeaderRole,
      ReadRole,
      StarredRole,
      UrlRole
    };

    explicit ArticleList(SidebarModel* sidebar, QObject* parent = nullptr);

    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rowCount(); }
    int unread() const;

    // Loads articles of given item. "keep_id" stays listed even if it no longer matches.
    void load(RootItem* item, int keep_id = 0);
    RootItem* item() const { return m_item; }

    void setUnreadOnly(bool only) { m_unreadOnly = only; }
    void setOldestFirst(bool oldest) { m_oldestFirst = oldest; }
    void setSearch(const QString& text);

    const Message* message(int row) const;
    const Message* messageById(int id) const;
    bool setRead(int id, bool read);
    bool toggleStar(int id);
    QList<int> setRead(const QList<int>& ids, bool read);
    QList<int> unreadIds() const;

    static QString relativeDate(const QDateTime& date);
    static QString sectionOf(const QDateTime& date);

    Q_INVOKABLE int rowForId(int id) const;
    Q_INVOKABLE int idAt(int row) const;
    Q_INVOKABLE int nextUnread(int row) const;

  signals:
    void countChanged();
    void stateChanged();

  protected:
    bool filterAcceptsRow(int source_row, const QModelIndex& source_parent) const override;

  private:
    void refreshDates();
    const CleanArticle& digest(const Message& msg) const;

    SidebarModel* m_sidebar;
    MessagesModel* m_source;
    QPointer<RootItem> m_item;
    bool m_unreadOnly = false;
    bool m_oldestFirst = false;
    QString m_search;
    QSet<int> m_unreadAtLoad;
    mutable QHash<int, CleanArticle> m_digests;
    QHash<int, QString> m_feedIcons;
};

#endif
