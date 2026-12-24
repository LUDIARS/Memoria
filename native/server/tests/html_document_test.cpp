// Domain: native-foundation
#include "html/document.hpp"
#include "html/entities.hpp"
#include "html/open_graph.hpp"

#include "test.hpp"

using namespace memoria::server;
using html::Document;

namespace {

//要素ごとの "[content の値|中の文字]" を文書の順に並べる
std::string outline(std::string_view source) {
	const Document page = Document::parse(source);
	std::string out;
	const Document::NodeId none = page.find_element([&](Document::NodeId id) {
		out += "[" + page.attribute(id, "content").value_or("-") + "|" + page.text(id) + "]";
		return false;
	});
	CHECK_EQ(none, Document::kNone);
	return out;
}

html::OpenGraph open_graph(std::string_view source) {
	return html::read_open_graph(source, *net::parse_web_url("https://site.test/dir/page"));
}

}

//期待値は node-html-parser の結果
TEST(html_document_broken, "HTML: 閉じ忘れ・入れ子の誤り・書きかけのタグ") {
	CHECK_STR(outline("<ul><li>a<li>b</ul>c"), "[-|ab][-|a][-|b]");
	CHECK_STR(outline("<h3>a<h3>b"), "[-|a][-|b]");
	CHECK_STR(outline("<div>a<p>b</div>c"), "[-|ab][-|b]");
	CHECK_STR(outline("a<br>b<title>x<br/>y</title>"), "[-|\n][-|x\ny][-|\n]");
	CHECK_STR(outline("<script>if (a<b) '<p>'</script><p>c</p>"), "[-|if (a<b) '<p>'][-|c]");
	CHECK_STR(outline("<p>a</P></p><!-- <p>x</p> --><p>b"), "[-|a][-|b]");
}

TEST(html_document_attributes, "HTML: 属性の引用符・重なり・大文字") {
	CHECK_STR(outline("<meta content=\"a>b\">"), "[a>b|]");
	CHECK_STR(outline("<meta content='a' CONTENT=\"b\" content=c>"), "[b|]");
	CHECK_STR(outline("<meta content = q/>"), "[q|]");
	CHECK_STR(outline("<meta content>"), "[|]");
	CHECK_STR(outline("<meta　content=\"全角&amp;amp;\">"), "[全角&amp;|]");
}

TEST(html_entities, "HTML: 実体参照") {
	CHECK_STR(html::decode_entities("&lt;&copy &copyx &notit; &hearts; &nosuch; &#128; &#x1F600; &#0; &#xD800; &#99999999999; &#; & &"),
		"<© ©x ¬it; ♥ &nosuch; € 😀 \uFFFD \uFFFD \uFFFD &#; & &");
	CHECK_STR(html::decode_entities("&NotNestedGreaterGreater;&amp"), "\u2AA2\u0338&");
}

TEST(open_graph_order, "リンクカード: 優先の順と、長さの上限") {
	const html::OpenGraph card = open_graph("<title> 題\n 名 </title><meta name='twitter:title' content=' T '><meta name=description content='a \n b'>"
		"<meta property='og:image' content='../絵.png'><meta property='og:type' content=''>");
	CHECK_STR(card.title, "T");
	CHECK_STR(card.description, "a b");
	CHECK_STR(card.image.value_or("-"), "https://site.test/%E7%B5%B5.png");
	CHECK_STR(card.site_name, "site.test");
	CHECK(!card.type);
	CHECK_STR(open_graph("<svg><title> 題\n 名 </title></svg><title>後</title>").title, "題 名");
	CHECK_EQ(open_graph("<title>" + std::string(300, 'x') + "</title>").title.size(), std::size_t{ 200 });
	CHECK(!open_graph("<meta property='og:image' content='http://[bad/'>").image);
}

TEST(html_document_large, "HTML: 深い入れ子と、閉じないタグの並びでも止まらない") {
	std::string deep;
	for (int i = 0; i < 100'000; ++i) deep += i % 2 == 0 ? "<a>x" : "<b>y";
	CHECK_STR(open_graph(deep + "<title>底</title>").title, "底");
	std::string comments;
	for (int i = 0; i < 100'000; ++i) comments += "<!--<b>";
	CHECK_STR(open_graph(comments + "<title>底</title>").title, "底");
}
