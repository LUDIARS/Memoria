// 本文の取り出しを比べる HTML。よくある形・崩れた形と、それらの部品を並べ替えて作ったもの
const page = (head, body) => `<!DOCTYPE html>\n<html lang="ja">\n<head>\n${head}\n</head>\n<body>\n${body}\n</body>\n</html>\n`;

const written = [
  '', '   ', 'ただの文', '<', '<>', '</', '<p', '&amp;&lt;b&gt;', '\ufeff<p>頭の印</p>',
  page('<meta charset="utf-8"><title>題名 &amp; 記号</title><style>body{color:red}</style><link rel="x" href="y">',
    '<header><nav><ul><li>一<li>二</ul></nav></header>\n\n\n\n<main><h1>見出し</h1><p>段落 1\t\t  <b>太字</b>と<a href="/">リンク</a>。<br>次の行<p>段落 2</main><script>var x = "<p>出ない</p>";</script><footer>&copy; 2025&nbsp;社</footer>'),
  page('<TITLE>大文字</TITLE><STYLE>x</STYLE>', '<SCRIPT>1</SCRIPT><P>あ<NOSCRIPT><img src=x>い</NOSCRIPT>う<PRE>  整形\n    済み\n\n\n\n  文 </PRE></P>'),
  page('<title>図</title>', '<svg viewBox="0 0 1 1"><title>図の題</title><text>図の文字</text></svg><iframe src="x">枠の中</iframe><object>物</object>後ろ'),
  page('<title>表</title>', '<table><tr><th>名<th>値<tr><td>a<td>1<td>2</table><select><option>一<option selected>二</select><textarea>\n\n\n\n欄 </textarea>'),
  page('<title>閉じ忘れ</title>', '<div>外<div>内<span>印</div>後<script>閉じない script'), '前<script>閉じない', '前<style>a{}<p>後', '前<noscript>中<p>後</p>', '前<svg>閉じない<g>中</g><p>後', '<script><script></script>後',
  '<script>a</SCRIPT>b</script>c', '<scr<script>ipt>x</script>y', '<script/>自分で閉じる</script>後', '<script src="a>b">x</script>後', '<!-- <script> -->見える<!-- 閉じない <p>x</p>',
  '<p>a&am<script></script>p;b</p>', '<p>&#12354;&#x1F600;&hellip;&notin;&nosuch;&lt;script&gt;x&lt;/script&gt;</p>', '全角　空白\u00a0と\u2003と\u200b\r\n\r\n\r\n\r\n改行', 'a\n\n\nb\n \n \nc\n\t\n\n\n\nd', '\t\t a \t b \t',
  '<pre>\n\n\n\n</pre><pre>x<b>y</b></pre>', '<a><a>x</a>y</a>', '<h3>a<h3>b<h3>c', '<b>a<div>b</div>c</b>', '<li>a<ul><li>b</ul><li>c', '<p>a<div>b</p>c</div>', '<td>a<td>b</tr>c', '<br/>x<br></br>y<BR>z', '<my-tag a=1>自前の<x:y>名前</x:y></my-tag>', '<1a>x</1a><a1>y</a1>',
  '<p title=\'a"b>c\'>d</p><p title="a>b" >e</p><p a="1"b="2">f</p>', '<![CDATA[ x <p>y</p> ]]>z', '<?xml version="1.0"?><p>x</p>', '<link>a</link><meta>b</meta><meta/>c', `<div>${'<div>'.repeat(500)}深い${'</div>'.repeat(500)}`, `<p>${'長い文😀 '.repeat(8000)}</p>`,
];

const PARTS = [
  '<div>', '</div>', '<p>', '</p>', '<P>', '</P>', '<b>', '</b>', '<li>', '</li>', '<ul>', '</ul>', '<h3>', '</h3>', '<td>', '<tr>', '</table>', '<a href="x>y">', '</a>', '<br>', '<br/>', '<img src=\'a\'>',
  '<script>', '</script>', '<style>', '</style>', '<noscript>', '</noscript>', '<pre>', '</pre>', '<svg>', '</svg>', '<SVG/>', '<iframe>', '</iframe>', '<title>', '</title>', '<meta name=x>', '<link>', '<!--', '-->', '<!-- c -->',
  '文', 'x', ' ', '  ', '\n', '\n\n\n', '\t', '&amp;', '&am', 'p;', '&nbsp;', '&#65', ';', '<', '>', '"', '\'', '/', '😀', '<x-y z>', '</x-y>', '<p/>',
];

/** 毎回同じ並びになる乱数 (mulberry32)。 */
function random(seed) {
  let state = seed;
  return () => {
    state = (state + 0x6d2b79f5) | 0;
    let mixed = Math.imul(state ^ (state >>> 15), 1 | state);
    mixed = (mixed + Math.imul(mixed ^ (mixed >>> 7), 61 | mixed)) ^ mixed;
    return ((mixed ^ (mixed >>> 14)) >>> 0) / 4294967296;
  };
}

function shuffled(count) {
  const next = random(20251224);
  return Array.from({ length: count }, () => Array.from({ length: 2 + Math.floor(next() * 28) }, () => PARTS[Math.floor(next() * PARTS.length)]).join(''));
}

export const htmlSamples = [...written, ...shuffled(3000)];
