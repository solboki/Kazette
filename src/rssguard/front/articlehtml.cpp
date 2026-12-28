// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#include "articlehtml.h"

#include <librssguard/3rd-party/gumbo/src/gumbo.h>

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QUrlQuery>

namespace {
  constexpr int MAX_DEPTH = 180;
  using S = QString;

  const QSet<S>& keptTags() {
    static const QSet<S> tags = {
      "p",    "br",   "hr",    "h1",    "h2",    "h3",    "h4",  "h5",         "h6",      "ul",     "ol",
      "li",   "dl",   "dt",    "dd",    "pre",   "code",  "em",  "strong",     "b",       "i",      "u",
      "s",    "del",  "ins",   "sub",   "sup",   "small", "a",   "blockquote", "mark",    "img",    "figure",
      "table", "thead", "tbody", "tfoot", "tr",  "td",    "th",  "caption",    "figcaption", "div", "details",
      "summary", "abbr", "q",  "cite",  "kbd",   "samp",  "var", "video",      "audio",   "source"};
    return tags;
  }

  const QSet<S>& droppedTags() {
    static const QSet<S> tags = {"script", "style",  "noscript", "head",  "title",    "form",   "input",
                                 "button", "select", "textarea", "object", "embed",   "svg",    "math",
                                 "template", "link", "meta",     "nav",   "applet",   "frame",  "frameset"};
    return tags;
  }

  const QSet<S>& blockTags() {
    static const QSet<S> tags = {"p",  "br", "hr", "h1", "h2", "h3",  "h4",         "h5",     "h6",
                                 "li", "dt", "dd", "tr", "td", "div", "blockquote", "figure", "figcaption",
                                 "pre", "section", "article"};
    return tags;
  }

  S attribute(const GumboElement& el, const char* name) {
    const GumboAttribute* a = gumbo_get_attribute(&el.attributes, name);
    return a == nullptr ? S() : S::fromUtf8(a->value).trimmed();
  }

  class Cleaner {
    public:
      explicit Cleaner(QUrl base) : m_base(std::move(base)) {}

      void walk(const GumboNode* node, int depth) {
        if (depth > MAX_DEPTH) {
          return;
        }

        switch (node->type) {
          case GUMBO_NODE_TEXT:
          case GUMBO_NODE_WHITESPACE:
          case GUMBO_NODE_CDATA: {
            const S text = S::fromUtf8(node->v.text.text);
            m_html += text.toHtmlEscaped();
            m_text += text;
            break;
          }

          case GUMBO_NODE_ELEMENT:
            element(node, depth);
            break;

          default:
            break;
        }
      }

      CleanArticle result() {
        CleanArticle res;
        res.html = m_html;
        res.text = m_text.simplified();
        res.firstImage = m_firstImage;
        res.words = res.text.isEmpty() ? 0 : int(res.text.count(QLatin1Char(' '))) + 1;
        return res;
      }

    private:
      void children(const GumboElement& el, int depth) {
        for (unsigned i = 0; i < el.children.length; i++) {
          walk(static_cast<const GumboNode*>(el.children.data[i]), depth + 1);
        }
      }

      S webUrl(const S& raw, bool allow_mail = false) const {
        if (raw.isEmpty()) {
          return {};
        }

        const QUrl url = m_base.isValid() ? m_base.resolved(QUrl(raw)) : QUrl(raw);
        const S scheme = url.scheme().toLower();

        if (scheme == "http" || scheme == "https" || (allow_mail && scheme == "mailto")) {
          return S::fromUtf8(url.toEncoded());
        }

        return {};
      }

      void image(const GumboElement& el) {
        S src = attribute(el, "src");

        // Many sites put a placeholder in "src" and the real picture elsewhere.
        for (const char* lazy : {"data-src", "data-lazy-src", "data-original", "data-orig-file"}) {
          const S candidate = attribute(el, lazy);
          if (!candidate.isEmpty() && !candidate.startsWith("data:")) {
            src = candidate;
            break;
          }
        }

        if (src.isEmpty() || src.startsWith("data:image/gif") || src.startsWith("data:image/svg")) {
          const S set = attribute(el, "srcset").isEmpty() ? attribute(el, "data-srcset") : attribute(el, "srcset");
          if (!set.isEmpty()) {
            src = set.split(QLatin1Char(',')).last().trimmed().section(QLatin1Char(' '), 0, 0);
          }
        }

        static const QRegularExpression raster("^data:image/(png|jpe?g|webp|gif|avif);base64,[A-Za-z0-9+/=\\s]+$",
                                               QRegularExpression::CaseInsensitiveOption);
        const bool inlined = src.startsWith("data:") && raster.match(src).hasMatch();
        const S url = inlined ? src : webUrl(src);

        if (url.isEmpty()) {
          return;
        }

        bool ok_w = false, ok_h = false;
        const int w = attribute(el, "width").toInt(&ok_w);
        const int h = attribute(el, "height").toInt(&ok_h);
        static const QRegularExpression tracker("(feedburner\\.com/~|/pixel[./?]|doubleclick\\.|/count\\.gif|stats\\.wordpress|"
                                                "feedsportal\\.com|/tracking?/|matomo\\.php|piwik\\.php)",
                                                QRegularExpression::CaseInsensitiveOption);

        if ((ok_w && w <= 3) || (ok_h && h <= 3) || tracker.match(url.left(400)).hasMatch()) {
          return;
        }

        const bool tiny = (ok_w && w < 64) || (ok_h && h < 64);

        if (m_firstImage.isEmpty() && !tiny && !inlined) {
          m_firstImage = QUrl::fromEncoded(url.toUtf8());
        }

        m_html += "<img loading=\"lazy\" src=\"" + url.toHtmlEscaped() + "\"";

        if (tiny) {
          m_html += " class=\"petite\"";
        }
        if (ok_w && ok_h && w > 0 && h > 0) {
          m_html += S(" width=\"%1\" height=\"%2\"").arg(w).arg(h);
        }

        m_html += " alt=\"" + attribute(el, "alt").toHtmlEscaped() + "\">";
      }

      void embed(const GumboElement& el) {
        const S src = webUrl(attribute(el, "src").isEmpty() ? attribute(el, "data-src") : attribute(el, "src"));

        if (src.isEmpty()) {
          return;
        }

        const QUrl url(src);
        const S host = url.host().toLower();
        static const QRegularExpression youtube("/embed/([A-Za-z0-9_-]{6,20})");
        const auto yt = youtube.match(url.path());
        S target = src, picture, label = S::fromUtf8("Ouvrir le contenu intégré");

        // Embedded players are replaced by a card: nothing is loaded from the platform's scripts.
        if ((host.endsWith("youtube.com") || host.endsWith("youtube-nocookie.com")) && yt.hasMatch()) {
          target = "https://www.youtube.com/watch?v=" + yt.captured(1);
          picture = "https://i.ytimg.com/vi/" + yt.captured(1) + "/hqdefault.jpg";
          label = S::fromUtf8("Regarder sur YouTube");

          if (m_firstImage.isEmpty()) {
            m_firstImage = QUrl(picture);
          }
        }
        else if (host.endsWith("vimeo.com")) {
          label = "Regarder sur Vimeo";
        }
        else if (host.endsWith("dailymotion.com")) {
          label = "Regarder sur Dailymotion";
        }

        m_html += "<a class=\"lecteur\" href=\"" + target.toHtmlEscaped() + "\">";
        if (!picture.isEmpty()) {
          m_html += "<img src=\"" + picture + "\" alt=\"\">";
        }
        m_html += "<span>▶&ensp;" + label.toHtmlEscaped() + "<small>" + host.toHtmlEscaped() + "</small></span></a>";
      }

      void element(const GumboNode* node, int depth) {
        const GumboElement& el = node->v.element;
        const S tag = S::fromLatin1(gumbo_normalized_tagname(el.tag));

        if (tag == "img") {
          image(el);
          return;
        }
        if (tag == "iframe") {
          embed(el);
          return;
        }
        if (droppedTags().contains(tag) || el.tag_namespace != GUMBO_NAMESPACE_HTML) {
          return;
        }

        if (blockTags().contains(tag)) {
          m_text += QLatin1Char(' ');
        }

        if (!keptTags().contains(tag)) {
          children(el, depth);
          return;
        }

        // The page title is the only top-level heading.
        const S out = tag == "h1" ? S("h2") : tag;
        S open = "<" + out;

        if (tag == "a") {
          const S href = webUrl(attribute(el, "href"), true);
          if (!href.isEmpty()) {
            open += " href=\"" + href.toHtmlEscaped() + "\"";
          }
        }
        else if (tag == "video" || tag == "audio" || tag == "source") {
          const S src = webUrl(attribute(el, "src"));
          if (!src.isEmpty()) {
            open += " src=\"" + src.toHtmlEscaped() + "\"";
          }
          else if (tag == "source") {
            return;
          }
          if (tag != "source") {
            open += " controls preload=\"none\"";
          }
          if (tag == "video") {
            const S poster = webUrl(attribute(el, "poster"));
            if (!poster.isEmpty()) {
              open += " poster=\"" + poster.toHtmlEscaped() + "\"";
            }
          }
        }
        else if (tag == "td" || tag == "th") {
          for (const char* span : {"colspan", "rowspan"}) {
            const int n = attribute(el, span).toInt();
            if (n > 1 && n < 100) {
              open += S(" %1=\"%2\"").arg(S::fromLatin1(span)).arg(n);
            }
          }
        }
        else if (tag == "ol") {
          const int start = attribute(el, "start").toInt();
          if (start > 1) {
            open += S(" start=\"%1\"").arg(start);
          }
        }

        const bool wide = tag == "table";
        m_html += (wide ? S("<div class=\"tableau\">") : S()) + open + ">";

        if (tag == "br" || tag == "hr" || tag == "source") {
          return;
        }

        children(el, depth);
        m_html += "</" + out + ">" + (wide ? S("</div>") : S());

        if (blockTags().contains(tag)) {
          m_text += QLatin1Char(' ');
        }
      }

      QUrl m_base;
      S m_html;
      S m_text;
      QUrl m_firstImage;
  };
} // namespace

CleanArticle ArticleHtml::clean(const QString& html, const QUrl& base) {
  static const QRegularExpression any_tag("<[a-zA-Z!/]");
  QString source = html;

  if (!source.contains(any_tag)) {
    // Plain text: keep the paragraphs.
    static const QRegularExpression blank("\\n\\s*\\n");
    source = "<p>" + source.trimmed().split(blank).join("</p><p>").replace('\n', "<br>") + "</p>";
  }

  const QByteArray utf8 = source.toUtf8();
  GumboOutput* output = gumbo_parse_with_options(&kGumboDefaultOptions, utf8.constData(), size_t(utf8.size()));
  Cleaner cleaner(base);

  if (output != nullptr) {
    cleaner.walk(output->root, 0);
    gumbo_destroy_output(&kGumboDefaultOptions, output);
  }

  return cleaner.result();
}

QString ArticleHtml::plainText(const QString& html) {
  if (!html.contains('<') && !html.contains('&')) {
    return html.simplified();
  }

  return clean(html.contains('<') ? html : "<p>" + html + "</p>", {}).text;
}
