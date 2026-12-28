// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#include "sidebarmodel.h"

#include <librssguard/core/feedsmodel.h>
#include <librssguard/miscellaneous/application.h>
#include <librssguard/miscellaneous/feedreader.h>
#include <librssguard/services/abstract/category.h>
#include <librssguard/services/abstract/feed.h>
#include <librssguard/services/abstract/importantnode.h>
#include <librssguard/services/abstract/labelsnode.h>
#include <librssguard/services/abstract/recyclebin.h>
#include <librssguard/services/abstract/serviceroot.h>
#include <librssguard/services/abstract/unreadnode.h>

#include <algorithm>

SidebarModel::SidebarModel(QObject* parent) : QAbstractListModel(parent) {
  auto* feeds = qApp->feedReader()->feedsModel();

  // Many small notifications arrive during synchronization, group them.
  m_timer.setSingleShot(true);
  m_timer.setInterval(40);
  connect(&m_timer, &QTimer::timeout, this, &SidebarModel::rebuild);

  auto structure = [this]() {
    m_iconRevision++;
    scheduleRebuild();
  };

  connect(feeds, &QAbstractItemModel::rowsInserted, this, structure);
  connect(feeds, &QAbstractItemModel::rowsRemoved, this, structure);
  connect(feeds, &QAbstractItemModel::rowsMoved, this, structure);
  connect(feeds, &QAbstractItemModel::modelReset, this, structure);
  connect(feeds, &QAbstractItemModel::layoutChanged, this, &SidebarModel::scheduleRebuild);
  connect(feeds, &QAbstractItemModel::dataChanged, this, &SidebarModel::scheduleRebuild);
}

void SidebarModel::scheduleRebuild() {
  if (!m_timer.isActive()) {
    m_timer.start();
  }
}

int SidebarModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : int(m_rows.size());
}

QHash<int, QByteArray> SidebarModel::roleNames() const {
  return {{KeyRole, "key"},
          {TypeRole, "type"},
          {TitleRole, "title"},
          {UnreadRole, "unread"},
          {DepthRole, "depth"},
          {ExpandedRole, "expanded"},
          {IconUrlRole, "iconUrl"},
          {ErrorRole, "error"},
          {FetchingRole, "fetching"}};
}

QVariant SidebarModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() >= m_rows.size()) {
    return {};
  }

  const Row& row = m_rows.at(index.row());

  switch (role) {
    case KeyRole:
      return row.key;
    case TypeRole:
      return row.type;
    case TitleRole:
    case Qt::DisplayRole:
      return row.title;
    case UnreadRole:
      return row.unread;
    case DepthRole:
      return row.depth;
    case ExpandedRole:
      return row.expanded;
    case IconUrlRole:
      return row.iconUrl;
    case ErrorRole:
      return row.error;
    case FetchingRole:
      return row.fetching;
    default:
      return {};
  }
}

QString SidebarModel::keyOf(const RootItem* item) {
  if (item == nullptr || item->account() == nullptr) {
    return {};
  }

  // Remote identifiers survive a synchronization of subscriptions, local ones might not.
  const QString id = item->customId().isEmpty() ? QString::number(item->id()) : item->customId();
  const bool single = item->kind() != RootItem::Kind::Feed && item->kind() != RootItem::Kind::Category &&
                      item->kind() != RootItem::Kind::Label;

  return QStringLiteral("%1/%2/%3")
    .arg(QString::number(item->account()->accountId()), QString::number(int(item->kind())), single ? QString() : id);
}

RootItem* SidebarModel::itemForKey(const QString& key) const {
  if (key.isEmpty()) {
    return nullptr;
  }

  return qApp->feedReader()->feedsModel()->rootItem()->getItemFromSubTree([&key](const RootItem* item) {
    return item->kind() != RootItem::Kind::Root && keyOf(item) == key;
  });
}

QString SidebarModel::iconUrl(const RootItem* feed) const {
  return feed == nullptr || feed->icon().isNull()
           ? QString()
           : QStringLiteral("image://flux/%1?%2").arg(feed->id()).arg(m_iconRevision);
}

void SidebarModel::append(QList<Row>& rows, RootItem* item, const QString& type, const QString& title, int depth) const {
  Row row;
  row.key = keyOf(item);
  row.type = type;
  row.title = title;
  row.depth = depth;
  row.unread = type == QLatin1String("starred") || type == QLatin1String("bin") ? 0 : item->countOfUnreadMessages();
  row.expanded = !m_collapsed.contains(row.key);

  if (const Feed* feed = item->toFeed(); feed != nullptr && item->kind() == RootItem::Kind::Feed) {
    row.iconUrl = iconUrl(feed);
    row.fetching = feed->status() == Feed::Status::Fetching;

    switch (feed->status()) {
      case Feed::Status::NetworkError:
      case Feed::Status::AuthError:
      case Feed::Status::ParsingError:
      case Feed::Status::OtherError:
      case Feed::Status::SqlError:
      case Feed::Status::FilteringError:
        row.error = feed->statusString().isEmpty() ? tr("This feed could not be refreshed") : feed->statusString();
        break;
      default:
        break;
    }
  }

  rows.append(row);
}

void SidebarModel::appendChildren(QList<Row>& rows, RootItem* parent, int depth) const {
  QList<RootItem*> categories = parent->childItems(RootItem::Kind::Category);
  QList<RootItem*> feeds = parent->childItems(RootItem::Kind::Feed);
  auto by_title = [](const RootItem* a, const RootItem* b) {
    return QString::localeAwareCompare(a->title().toLower(), b->title().toLower()) < 0;
  };

  std::sort(categories.begin(), categories.end(), by_title);
  std::sort(feeds.begin(), feeds.end(), by_title);

  auto hidden = [this](RootItem* item) {
    return m_onlyUnread && item->countOfUnreadMessages() <= 0 && keyOf(item) != m_selectedKey;
  };

  for (RootItem* category : std::as_const(categories)) {
    if (hidden(category)) {
      continue;
    }

    append(rows, category, QStringLiteral("folder"), category->title(), depth);

    if (rows.constLast().expanded) {
      appendChildren(rows, category, depth + 1);
    }
  }

  for (RootItem* feed : std::as_const(feeds)) {
    if (!hidden(feed)) {
      append(rows, feed, QStringLiteral("feed"), feed->title(), depth);
    }
  }
}

void SidebarModel::rebuild() {
  QList<Row> rows;
  const auto roots = qApp->feedReader()->feedsModel()->serviceRoots();

  for (ServiceRoot* root : roots) {
    if (roots.size() > 1) {
      append(rows, root, QStringLiteral("account"), root->title(), 0);
      if (!rows.constLast().expanded) {
        continue;
      }
    }

    append(rows, root, QStringLiteral("all"), tr("All articles"), 0);

    if (root->unreadNode() != nullptr) {
      append(rows, root->unreadNode(), QStringLiteral("unread"), tr("Unread"), 0);
    }
    if (root->importantNode() != nullptr) {
      append(rows, root->importantNode(), QStringLiteral("starred"), tr("Favorites"), 0);
    }

    Row header;
    header.key = keyOf(root) + QStringLiteral("#flux");
    header.type = QStringLiteral("header");
    header.title = tr("Subscriptions");
    rows.append(header);
    appendChildren(rows, root, 0);
    if (rows.constLast().key == header.key) {
      rows.removeLast();
    }

    if (root->labelsNode() != nullptr && !root->labelsNode()->labels().isEmpty()) {
      header.key = keyOf(root) + QStringLiteral("#etiquettes");
      header.title = tr("Labels");
      rows.append(header);

      for (Label* label : root->labelsNode()->labels()) {
        append(rows, label, QStringLiteral("label"), label->title(), 0);
      }
    }
  }

  // Replace only the part that differs, so that the view keeps its position.
  int prefix = 0;
  while (prefix < rows.size() && prefix < m_rows.size() && rows.at(prefix).key == m_rows.at(prefix).key &&
         rows.at(prefix).type == m_rows.at(prefix).type) {
    prefix++;
  }

  int suffix = 0;
  while (suffix < rows.size() - prefix && suffix < m_rows.size() - prefix &&
         rows.at(rows.size() - 1 - suffix).key == m_rows.at(m_rows.size() - 1 - suffix).key &&
         rows.at(rows.size() - 1 - suffix).type == m_rows.at(m_rows.size() - 1 - suffix).type) {
    suffix++;
  }

  const int old_middle = int(m_rows.size()) - prefix - suffix;
  const int new_middle = int(rows.size()) - prefix - suffix;

  if (old_middle > 0) {
    beginRemoveRows({}, prefix, prefix + old_middle - 1);
    m_rows.remove(prefix, old_middle);
    endRemoveRows();
  }

  if (new_middle > 0) {
    beginInsertRows({}, prefix, prefix + new_middle - 1);
    for (int i = 0; i < new_middle; i++) {
      m_rows.insert(prefix + i, rows.at(prefix + i));
    }
    endInsertRows();
  }

  for (int i = 0; i < rows.size(); i++) {
    if (!(rows.at(i) == m_rows.at(i))) {
      m_rows[i] = rows.at(i);
      emit dataChanged(index(i), index(i));
    }
  }

  emit rebuilt();
}

int SidebarModel::rowForKey(const QString& key) const {
  // The account row and "all articles" share the same item: prefer the latter.
  for (int i = 0; i < m_rows.size(); i++) {
    if (m_rows.at(i).key == key && m_rows.at(i).type != QLatin1String("account")) {
      return i;
    }
  }

  return -1;
}

QString SidebarModel::keyAt(int row) const {
  return row >= 0 && row < m_rows.size() ? m_rows.at(row).key : QString();
}

void SidebarModel::toggle(const QString& key) {
  if (!m_collapsed.remove(key)) {
    m_collapsed.insert(key);
  }

  emit collapsedChanged(m_collapsed.values());
  rebuild();
}

void SidebarModel::setCollapsed(const QStringList& keys) {
  m_collapsed = QSet<QString>(keys.begin(), keys.end());
}

void SidebarModel::setSelectedKey(const QString& key) {
  m_selectedKey = key;
  if (m_onlyUnread) {
    scheduleRebuild();
  }
}

void SidebarModel::setOnlyUnread(bool only) {
  if (m_onlyUnread != only) {
    m_onlyUnread = only;
    emit onlyUnreadChanged();
    rebuild();
  }
}
