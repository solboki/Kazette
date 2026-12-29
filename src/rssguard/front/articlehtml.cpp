// Kazette. For license of this file, see <project-root-folder>/LICENSE.md.
#include "articlehtml.h"

#include <librssguard/3rd-party/gumbo/src/gumbo.h>

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QUrlQuery>

#include <algorithm>
#include <initializer_list>

namespace {
  constexpr int MAX_DEPTH = 180;
  constexpr int TOP_OF_PAGE = 300;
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

  // Text of a node, not much longer than the limit.
  void collect(const GumboNode* node, S& text, int limit, int depth = 0) {
    if (text.size() > limit || depth > MAX_DEPTH) {
      return;
    }
    if (node->type == GUMBO_NODE_TEXT || node->type == GUMBO_NODE_WHITESPACE) {
      // Blanks do not count: pages are full of them.
      const S piece = S::fromUtf8(node->v.text.text).simplified();
      if (!piece.isEmpty()) {
        text += QLatin1Char(' ') + piece;
      }
    }
    else if (node->type == GUMBO_NODE_ELEMENT) {
      const auto& nodes = node->v.element.children;
      for (unsigned i = 0; i < nodes.length; i++) {
        collect(static_cast<const GumboNode*>(nodes.data[i]), text, limit, depth + 1);
      }
    }
  }

  bool holds(const GumboNode* node, std::initializer_list<GumboTag> tags, int depth = 0) {
    if (node->type != GUMBO_NODE_ELEMENT || depth > MAX_DEPTH) {
      return false;
    }
    if (std::find(tags.begin(), tags.end(), node->v.element.tag) != tags.end()) {
      return true;
    }
    const auto& nodes = node->v.element.children;
    for (unsigned i = 0; i < nodes.length; i++) {
      if (holds(static_cast<const GumboNode*>(nodes.data[i]), tags, depth + 1)) {
        return true;
      }
    }
    return false;
  }

  // "Subscribers only" label of a site, alone in its block.
  bool isSubscriberLabel(const GumboNode* node) {
    static const QRegularExpression label(
      S::fromUtf8("^((cet |l.)?article |contenu )?(est )?(réservé|exclusif) (à nos|aux|pour les) abonnés$|"
                  "^(article |content )?(for )?subscribers?([ -]only)?( article| content)?$|"
                  "^(artikel )?(nur )?für abonnenten$|^(solo|exclusivo) para suscriptores$|"
                  "^(articolo )?riservato agli abbonati$|^(exclusivo|só|apenas) para assinantes$"),
      QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    S text;

    collect(node, text, 200);
    text = text.simplified();
    while (text.endsWith(QLatin1Char('.')) || text.endsWith(QLatin1Char(' '))) {
      text.chop(1);
    }
    return text.size() <= 60 && label.match(text).hasMatch() &&
           !holds(node, {GUMBO_TAG_IMG, GUMBO_TAG_VIDEO, GUMBO_TAG_IFRAME});
  }

  // Advertising or a call to follow the site, alone in its block.
  bool isPromotion(const GumboNode* node, bool top) {
    static const QRegularExpression anywhere(
      S::fromUtf8("^(publicité|publi-?reportage|annonce|advertisement|sponsored( content)?|anzeige|werbung|publicidad|"
                  "publicidade|pubblicità|advertentie|reklama?|реклама)([ ,.:-]*(votre |la suite|continue reading|"
                  "scroll).{0,80})?$|"
                  "^nos réseaux ?:?$|^(suivez|follow)[- ](nous|us)( (sur|on) .{1,60})?$|"
                  "^(suivez|ajoutez|retrouvez|follow|add)[- ].{0,120}(google (actualités|news|discover)|favoris google|whatsapp).{0,80}$|"
                  "^envie de faire .{0,30}économies.{0,60}codes? promo.{0,60}$|"
                  "^découvrez (tous )?nos (codes promo|bons plans).{0,60}$|"
                  "^(inscrivez|abonnez)-vous à (notre|la) newsletter.{0,80}$|"
                  "^publications qui peuvent vous intéresser$"),
      QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    // Date and number of comments, already shown or useless here.
    static const QRegularExpression above(S::fromUtf8("^\\d{1,4}$|^en ce moment ?:?$|"
                                                      "^(publié|mis à jour) le \\d{1,2}/\\d{1,2}/\\d{2,4}.{0,20}$"),
                                          QRegularExpression::CaseInsensitiveOption);
    S text;

    collect(node, text, 260);
    text = text.simplified();
    return text.size() <= 240 && (anywhere.match(text).hasMatch() || (top && above.match(text).hasMatch()));
  }

  void collectLinks(const GumboNode* node, S& text, int depth = 0) {
    if (node->type != GUMBO_NODE_ELEMENT || depth > MAX_DEPTH) {
      return;
    }
    if (node->v.element.tag == GUMBO_TAG_A) {
      collect(node, text, 400);
      return;
    }
    const auto& nodes = node->v.element.children;
    for (unsigned i = 0; i < nodes.length; i++) {
      collectLinks(static_cast<const GumboNode*>(nodes.data[i]), text, depth + 1);
    }
  }

  // Short list made only of links to sections or topics.
  bool isTopicList(const GumboNode* node) {
    const auto& nodes = node->v.element.children;
    int items = 0;

    for (unsigned i = 0; i < nodes.length; i++) {
      const auto* item = static_cast<const GumboNode*>(nodes.data[i]);
      if (item->type != GUMBO_NODE_ELEMENT) {
        continue;
      }

      S text, linked;
      collect(item, text, 400);
      collectLinks(item, linked);
      text = text.simplified();
      if (text.size() > 90 || text != linked.simplified()) {
        return false;
      }
      items++;
    }

    return items > 0 && items <= 8;
  }

  class Cleaner {
    public:
      Cleaner(QUrl base, bool page) : m_base(std::move(base)), m_page(page) {}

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
        static const QRegularExpression ads("(^|\\.)(doubleclick\\.net|googlesyndication\\.com|adnxs\\.com|taboola\\.com|outbrain\\.com|"
                                            "teads\\.tv|criteo\\.(com|net)|amazon-adsystem\\.com|smartadserver\\.com)$");

        if (ads.match(host).hasMatch()) {
          return;
        }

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

        // Leftovers of the page around the article.
        if (m_page && (((tag == "ul" || tag == "ol") && m_text.simplified().size() < TOP_OF_PAGE && isTopicList(node)) ||
                       isSubscriberLabel(node) || isPromotion(node, m_text.simplified().size() < TOP_OF_PAGE))) {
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
      bool m_page;
      S m_html;
      S m_text;
      QUrl m_firstImage;
  };
} // namespace

CleanArticle ArticleHtml::clean(const QString& html, const QUrl& base, bool page) {
  static const QRegularExpression any_tag("<[a-zA-Z!/]");
  QString source = html;

  if (!source.contains(any_tag)) {
    // Plain text: keep the paragraphs.
    static const QRegularExpression blank("\\n\\s*\\n");
    source = "<p>" + source.trimmed().split(blank).join("</p><p>").replace('\n', "<br>") + "</p>";
  }

  const QByteArray utf8 = source.toUtf8();
  GumboOutput* output = gumbo_parse_with_options(&kGumboDefaultOptions, utf8.constData(), size_t(utf8.size()));
  Cleaner cleaner(base, page);

  if (output != nullptr) {
    cleaner.walk(output->root, 0);
    gumbo_destroy_output(&kGumboDefaultOptions, output);
  }

  const CleanArticle result = cleaner.result();

  // Never lose an article because of what looks like leftovers.
  if (page) {
    const CleanArticle whole = clean(html, base, false);
    if (result.words * 2 < whole.words) {
      return whole;
    }
  }

  return result;
}

QString ArticleHtml::plainText(const QString& html) {
  if (!html.contains('<') && !html.contains('&')) {
    return html.simplified();
  }

  return clean(html.contains('<') ? html : "<p>" + html + "</p>", {}).text;
}
