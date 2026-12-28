// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#include "readerscheme.h"

#include <QBuffer>
#include <QWebEngineUrlRequestJob>

void ReaderScheme::requestStarted(QWebEngineUrlRequestJob* job) {
  auto* buffer = new QBuffer(job);

  buffer->setData(m_page);
  buffer->open(QIODevice::ReadOnly);
  job->reply("text/html;charset=utf-8", buffer);
}
