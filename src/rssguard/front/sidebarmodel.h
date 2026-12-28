// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#ifndef SIDEBARMODEL_H
#define SIDEBARMODEL_H

#include <librssguard/services/abstract/rootitem.h>

#include <QAbstractListModel>
#include <QPointer>
#include <QSet>
#include <QTimer>

// Flattens the account tree of the engine for a simple, foldable list.
class SidebarModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY rebuilt)
    Q_PROPERTY(bool onlyUnread READ onlyUnread WRITE setOnlyUnread NOTIFY onlyUnreadChanged)

  public:
    enum Role {
      KeyRole = Qt::UserRole + 1,
      TypeRole,
      TitleRole,
      UnreadRole,
      DepthRole,
      ExpandedRole,
      IconUrlRole,
      ErrorRole,
      FetchingRole
    };

    explicit SidebarModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    RootItem* itemForKey(const QString& key) const;
    static QString keyOf(const RootItem* item);
    QString iconUrl(const RootItem* feed) const;

    bool onlyUnread() const { return m_onlyUnread; }
    void setOnlyUnread(bool only);
    void setSelectedKey(const QString& key);
    void setCollapsed(const QStringList& keys);

    Q_INVOKABLE int rowForKey(const QString& key) const;
    Q_INVOKABLE QString keyAt(int row) const;
    Q_INVOKABLE void toggle(const QString& key);

  public slots:
    void rebuild();
    void scheduleRebuild();

  signals:
    void rebuilt();
    void onlyUnreadChanged();
    void collapsedChanged(const QStringList& keys);

  private:
    struct Row {
        QString key, type, title, iconUrl, error;
        int unread = 0, depth = 0;
        bool expanded = true, fetching = false;
        bool operator==(const Row& o) const {
          return key == o.key && type == o.type && title == o.title && iconUrl == o.iconUrl && error == o.error &&
                 unread == o.unread && depth == o.depth && expanded == o.expanded && fetching == o.fetching;
        }
    };

    void append(QList<Row>& rows, RootItem* item, const QString& type, const QString& title, int depth) const;
    void appendChildren(QList<Row>& rows, RootItem* parent, int depth) const;

    QList<Row> m_rows;
    QSet<QString> m_collapsed;
    QString m_selectedKey;
    bool m_onlyUnread = false;
    int m_iconRevision = 0;
    QTimer m_timer;
};

#endif
