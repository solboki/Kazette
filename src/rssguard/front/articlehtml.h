// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#ifndef ARTICLEHTML_H
#define ARTICLEHTML_H

#include <QString>
#include <QUrl>

// Result of cleaning untrusted article HTML.
struct CleanArticle {
    QString html;       // Whitelisted markup only: no script, style, form or event handler.
    QString text;       // Plain text, whitespace collapsed.
    QUrl firstImage;    // First meaningful picture.
    int words = 0;
};

namespace ArticleHtml {
  CleanArticle clean(const QString& html, const QUrl& base);
  QString plainText(const QString& html);
}

#endif
