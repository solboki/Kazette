// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#ifndef READERSCHEME_H
#define READERSCHEME_H

#include <QByteArray>
#include <QWebEngineUrlSchemeHandler>

// Serves the prepared article page. Unlike loadHtml(), it has no size limit.
class ReaderScheme : public QWebEngineUrlSchemeHandler {
    Q_OBJECT

  public:
    static constexpr char NAME[] = "kazette";

    using QWebEngineUrlSchemeHandler::QWebEngineUrlSchemeHandler;

    void setPage(const QByteArray& page) { m_page = page; }
    void requestStarted(QWebEngineUrlRequestJob* job) override;

  private:
    QByteArray m_page;
};

#endif
