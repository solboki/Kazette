// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#include "articlelist.h"

#include "sidebarmodel.h"

#include <librssguard/definitions/definitions.h>
#include <librssguard/miscellaneous/application.h>
#include <librssguard/services/abstract/feed.h>
#include <librssguard/services/abstract/serviceroot.h>

#include <QLocale>
#include <QTimer>

static constexpr int CLOCK_INTERVAL = 30 * 1000;

ArticleList::ArticleList(SidebarModel* sidebar, QObject* parent)
  : QSortFilterProxyModel(parent), m_sidebar(sidebar), m_source(new MessagesModel(this)) {
  setSourceModel(m_source);
  connect(this, &QAbstractItemModel::modelReset, this, &ArticleList::countChanged);
  connect(this, &QAbstractItemModel::rowsInserted, this, &ArticleList::countChanged);
  connect(this, &QAbstractItemModel::rowsRemoved, this, &ArticleList::countChanged);
  connect(m_source, &QAbstractItemModel::dataChanged, this, [this]() {
    emit countChanged();
    emit stateChanged();
  });

  // Ages and days go on while the list is on screen.
  auto* clock = new QTimer(this);
  connect(clock, &QTimer::timeout, this, &ArticleList::refreshDates);
  clock->start(CLOCK_INTERVAL);
}

QHash<int, QByteArray> ArticleList::roleNames() const {
  return {{IdRole, "articleId"},
          {TitleRole, "title"},
          {ExcerptRole, "excerpt"},
          {ImageRole, "image"},
          {FeedTitleRole, "feedTitle"},
          {FeedIconRole, "feedIcon"},
          {AuthorRole, "author"},
          {WhenRole, "when"},
          {HeaderRole, "header"},
          {ReadRole, "isRead"},
          {StarredRole, "isStarred"},
          {UrlRole, "url"}};
}

QString ArticleList::relativeDate(const QDateTime& date) {
  const QDateTime local = date.toLocalTime();
  const QDateTime now = QDateTime::currentDateTime();
  const qint64 secs = local.secsTo(now);
  const QLocale locale;

  if (secs >= 0 && secs < 60) {
    return tr("just now");
  }
  if (secs >= 0 && secs < 3600) {
    return tr("%1 min").arg(secs / 60);
  }
  if (local.date() == now.date()) {
    return local.time().toString(QStringLiteral("HH:mm"));
  }
  if (local.date() == now.date().addDays(-1)) {
    return tr("yesterday");
  }
  if (secs >= 0 && local.date().daysTo(now.date()) < 7) {
    return locale.toString(local.date(), QStringLiteral("ddd"));
  }

  return locale.toString(local.date(),
                         local.date().year() == now.date().year() ? QStringLiteral("d MMM") : QStringLiteral("d MMM yyyy"));
}

QString ArticleList::sectionOf(const QDateTime& date) {
  const qint64 days = date.toLocalTime().date().daysTo(QDate::currentDate());

  if (days <= 0) {
    return tr("Today");
  }
  if (days == 1) {
    return tr("Yesterday");
  }
  if (days < 7) {
    return tr("Last few days");
  }
  if (days < 31) {
    return tr("Last few weeks");
  }

  return tr("Older");
}

void ArticleList::refreshDates() {
  if (rowCount() > 0) {
    emit dataChanged(index(0, 0), index(rowCount() - 1, 0), {WhenRole, HeaderRole});
  }
}

const CleanArticle& ArticleList::digest(const Message& msg) const {
  auto it = m_digests.find(msg.m_id);

  if (it == m_digests.end()) {
    CleanArticle res = ArticleHtml::clean(msg.m_contents, QUrl(msg.m_url));

    if (res.firstImage.isEmpty()) {
      for (const auto& enclosure : msg.m_enclosures) {
        const QUrl url(enclosure->url());
        if (enclosure->mimeType().startsWith(QLatin1String("image/")) && url.scheme().startsWith(QLatin1String("http"))) {
          res.firstImage = url;
          break;
        }
      }
    }

    // Lists need only a short text.
    res.html.clear();
    res.text.truncate(280);
    it = m_digests.insert(msg.m_id, res);
  }

  return it.value();
}

QVariant ArticleList::data(const QModelIndex& index, int role) const {
  const Message* msg = index.isValid() ? message(index.row()) : nullptr;

  if (msg == nullptr) {
    return {};
  }

  switch (role) {
    case IdRole:
      return msg->m_id;
    case TitleRole:
    case Qt::DisplayRole: {
      const QString title = ArticleHtml::plainText(msg->m_title);
      return title.isEmpty() ? tr("Untitled") : title;
    }
    case ExcerptRole:
      return digest(*msg).text;
    case ImageRole:
      return digest(*msg).firstImage;
    case FeedTitleRole:
      return msg->m_feedTitle;
    case FeedIconRole:
      return m_feedIcons.value(msg->m_feedId);
    case AuthorRole:
      return msg->m_author;
    case WhenRole:
      return relativeDate(msg->m_created);
    case HeaderRole: {
      const QString section = sectionOf(msg->m_created);
      const Message* previous = index.row() > 0 ? message(index.row() - 1) : nullptr;
      return previous != nullptr && sectionOf(previous->m_created) == section ? QString() : section;
    }
    case ReadRole:
      return msg->m_isRead;
    case StarredRole:
      return msg->m_isImportant;
    case UrlRole:
      return msg->m_url;
    default:
      return {};
  }
}

int ArticleList::unread() const {
  return int(unreadIds().size());
}

QList<int> ArticleList::unreadIds() const {
  QList<int> ids;

  for (int i = 0; i < rowCount(); i++) {
    const Message* msg = message(i);
    if (msg != nullptr && !msg->m_isRead) {
      ids.append(msg->m_id);
    }
  }

  return ids;
}

void ArticleList::load(RootItem* item, int keep_id) {
  const bool same = item != nullptr && item == m_item;

  m_item = item;
  if (!same) {
    m_digests.clear();
  }

  m_feedIcons.clear();
  m_unreadAtLoad.clear();
  m_source->clearSortStates();
  m_source->addSortState(MSG_MDL_DCREATED_INDEX,
                         m_oldestFirst ? Qt::SortOrder::AscendingOrder : Qt::SortOrder::DescendingOrder,
                         true);

  if (item != nullptr && item->account() != nullptr) {
    const auto feeds = item->account()->getSubTreeFeeds();
    for (const Feed* feed : feeds) {
      m_feedIcons.insert(feed->id(), m_sidebar->iconUrl(feed));
    }
  }

  // Rows are filtered once the snapshot of unread articles is known.
  m_source->setAdditionalArticleId(keep_id);
  m_source->loadMessages(item, true);

  for (const Message& msg : std::as_const(m_source->messages())) {
    if (!msg.m_isRead || msg.m_id == keep_id) {
      m_unreadAtLoad.insert(msg.m_id);
    }
  }

  invalidateFilter();
  // The first article of a day may have changed.
  refreshDates();
  emit countChanged();
}

void ArticleList::setSearch(const QString& text) {
  m_search = text.trimmed();
  invalidateFilter();
  // The first article of a day may have changed.
  refreshDates();
  emit countChanged();
}

bool ArticleList::filterAcceptsRow(int source_row, const QModelIndex& source_parent) const {
  Q_UNUSED(source_parent)

  const Message& msg = static_cast<const MessagesModel*>(m_source)->messageForRow(source_row);

  // Articles read since the list was loaded stay in place.
  if (m_unreadOnly && !m_unreadAtLoad.contains(msg.m_id)) {
    return false;
  }

  return m_search.isEmpty() || msg.m_title.contains(m_search, Qt::CaseInsensitive) ||
         msg.m_feedTitle.contains(m_search, Qt::CaseInsensitive) ||
         msg.m_author.contains(m_search, Qt::CaseInsensitive) ||
         msg.m_contents.contains(m_search, Qt::CaseInsensitive);
}

const Message* ArticleList::message(int row) const {
  const QModelIndex source = mapToSource(index(row, 0));

  return source.isValid() ? &static_cast<const MessagesModel*>(m_source)->messageForRow(source.row()) : nullptr;
}

const Message* ArticleList::messageById(int id) const {
  const int row = m_source->rowForMessage(id);

  return row >= 0 ? &static_cast<const MessagesModel*>(m_source)->messageForRow(row) : nullptr;
}

bool ArticleList::setRead(int id, bool read) {
  const int row = m_source->rowForMessage(id);

  if (row < 0 || m_item.isNull()) {
    return false;
  }

  m_source->setMessageRead(row, read ? RootItem::ReadStatus::Read : RootItem::ReadStatus::Unread);
  return true;
}

QList<int> ArticleList::setRead(const QList<int>& ids, bool read) {
  QModelIndexList indexes;
  QList<int> changed;

  if (m_item.isNull()) {
    return changed;
  }

  for (const int id : ids) {
    const int row = m_source->rowForMessage(id);
    if (row >= 0) {
      indexes.append(m_source->index(row, 0));
      changed.append(id);
    }
  }

  if (!indexes.isEmpty()) {
    m_source->setBatchMessagesRead(indexes, read ? RootItem::ReadStatus::Read : RootItem::ReadStatus::Unread);
  }

  return changed;
}

bool ArticleList::toggleStar(int id) {
  const int row = m_source->rowForMessage(id);

  if (row < 0 || m_item.isNull()) {
    return false;
  }

  m_source->switchMessageImportance(row);
  return true;
}

int ArticleList::rowForId(int id) const {
  const int row = m_source->rowForMessage(id);
  return row < 0 ? -1 : mapFromSource(m_source->index(row, 0)).row();
}

int ArticleList::idAt(int row) const {
  const Message* msg = message(row);
  return msg == nullptr ? 0 : msg->m_id;
}

int ArticleList::nextUnread(int row) const {
  for (int pass = 0; pass < 2; pass++) {
    const int from = pass == 0 ? row + 1 : 0;
    const int to = pass == 0 ? rowCount() : row;

    for (int i = from; i < to; i++) {
      const Message* msg = message(i);
      if (msg != nullptr && !msg->m_isRead) {
        return i;
      }
    }
  }

  return -1;
}
