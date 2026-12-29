package main

import (
	"net/url"
	"strings"
	"testing"
)

func TestAdsAreRemovedFromTheArticle(t *testing.T) {
	paragraph := "<p>" + strings.Repeat("Un vrai paragraphe de l'article, assez long pour compter. ", 6) + "</p>"
	page := `<html><head><title>T</title></head><body><article class="article-ad-free"><h1>Titre</h1>` + paragraph +
		`<div class="ad-slot">PUB-UN</div><div class="ed__a-cta-cm is--center"><p><a href="/x">PUB-DEUX</a></p></div>` + paragraph +
		`<div id="taboola-mid"><p>PUB-TROIS</p></div><p><a rel="nofollow sponsored" href="https://m.example/">PUB-QUATRE</a></p>` +
		`<p>Chez <a rel="sponsored" href="https://m.example/">GARDER-LIEN</a>, le prix a baissé cette semaine.</p>` +
		`<p class="gradient shadow">GARDER-CLASSE : une phrase normale, avec une virgule.</p>` + paragraph + `</article></body></html>`
	base, _ := url.Parse("https://example.org/a")
	content, err := renderReadablePage([]byte(page), base, false)
	if err != nil {
		t.Fatal(err)
	}
	if strings.Contains(content, "PUB-") {
		t.Errorf("advertising left: %s", content)
	}
	for _, kept := range []string{"GARDER-LIEN", "GARDER-CLASSE", "Un vrai paragraphe"} {
		if !strings.Contains(content, kept) {
			t.Errorf("%s was removed", kept)
		}
	}
}
