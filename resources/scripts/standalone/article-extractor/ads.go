package main

import (
	"regexp"
	"strings"

	"github.com/go-shiori/dom"
	"golang.org/x/net/html"
)

// Words of a class or an identifier that only advertising uses.
var adWords = map[string]bool{
	"taboola": true, "outbrain": true, "teads": true, "adsbygoogle": true, "adsense": true, "adslot": true,
	"adunit": true, "adbox": true, "adcontainer": true, "adwrapper": true, "adzone": true, "advert": true,
	"adverts": true, "advertisement": true, "advertisements": true, "advertising": true, "advertorial": true,
	"publicite": true, "publicidad": true, "pubblicita": true, "werbung": true, "anzeige": true, "dfp": true,
	"ligatus": true, "criteo": true, "sponsored": true, "sponsorise": true, "affiliate": true, "affiliation": true,
}

// Words also used elsewhere: only a short block is removed.
var promoWords = map[string]bool{
	"cta": true, "promo": true, "promos": true, "sponsor": true, "newsletter": true, "ads": true, "ad": true, "pub": true,
}

var adHosts = regexp.MustCompile(`(?i)(doubleclick\.net|googlesyndication\.com|googleadservices\.com|adnxs\.com|taboola\.com|outbrain\.com|teads\.tv|criteo\.(com|net)|amazon-adsystem\.com|smartadserver\.com)`)

var classSeparator = regexp.MustCompile(`[^a-z0-9]+`)

const promoMaxLength = 300

func textLength(node *html.Node) int {
	return len(strings.Join(strings.Fields(dom.TextContent(node)), " "))
}

func isAd(node *html.Node, length int) bool {
	for _, name := range []string{"data-ad", "data-ad-slot", "data-ad-client", "data-ad-unit", "data-google-query-id"} {
		if dom.HasAttribute(node, name) {
			return true
		}
	}
	if node.Data == "iframe" {
		return adHosts.MatchString(dom.GetAttribute(node, "src"))
	}
	if node.Data == "ins" && dom.GetAttribute(node, "class") == "" {
		return false // Inserted text.
	}
	for _, word := range classSeparator.Split(strings.ToLower(dom.ClassName(node)+" "+dom.ID(node)), -1) {
		if adWords[word] || (promoWords[word] && length <= promoMaxLength) {
			return true
		}
	}
	return false
}

// A block that holds nothing but paid links.
func isPaidLink(node *html.Node, length int) bool {
	if length == 0 || length > promoMaxLength || (node.Data != "p" && node.Data != "div" && node.Data != "li") {
		return false
	}
	paid := 0
	for _, link := range dom.GetElementsByTagName(node, "a") {
		if strings.Contains(strings.ToLower(dom.GetAttribute(link, "rel")), "sponsored") {
			paid += textLength(link)
		}
	}
	return paid >= length
}

// removeAds takes advertising blocks out of the page before the article is searched.
func removeAds(doc *html.Node) {
	body := dom.QuerySelector(doc, "body")
	if body == nil {
		return
	}
	limit := textLength(body) / 3

	var walk func(*html.Node)
	walk = func(node *html.Node) {
		for child := node.FirstChild; child != nil; {
			next := child.NextSibling
			if child.Type == html.ElementNode {
				length := textLength(child)
				holder := child.Data == "article" || child.Data == "main" || child.Data == "h1" ||
					dom.QuerySelector(child, "article, h1") != nil
				if !holder && length <= limit && (isAd(child, length) || isPaidLink(child, length)) {
					node.RemoveChild(child)
				} else {
					walk(child)
				}
			}
			child = next
		}
	}
	walk(body)
}
