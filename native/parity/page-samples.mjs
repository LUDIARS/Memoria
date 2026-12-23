// 保存した会話と Notion のページの見本と、部品を並べ替えて作った HTML。読んだ発言・ブロック・本文を比べる
import { makeRandom } from './lib/samples.mjs';

const messages = [
  '<title> 会話 &amp; 題名 </title><div data-message-author-role="user" data-message-id="1">質問  \n\n  です\t\t続き<br>次<b>太字</b></div><div data-message-author-role="assistant" data-message-id="2"><p>答え</p>\n<p>二つ目&nbsp; </p></div><div data-message-author-role="system" data-message-id="3">仕組み</div><div data-message-author-role="tool" data-message-id="">道具</div><div data-message-author-role="user">番号なし</div><div data-message-author-role data-message-id="5"> \u3000\n </div>',
  '<div data-testid="user-message">質問</div><div data-testid="message-content">答え<span data-testid="user-message">中の質問</span></div><div class="font-user-message">古い画面</div>',
  '<div class="font-user-message">質問</div><div class="x font-claude-message y">答え</div><div class="font-claude-message USER">大文字</div><div class="font-claude-messages">違う</div>',
  '<user-query>質問</user-query><MODEL-RESPONSE>答え</MODEL-RESPONSE><model-response> </model-response>', '<div data-test-id="the-response-1">答え</div><div data-test-id="user-1">質問</div><div class="conversation-turn User">番</div><div class="conversation-turn">番 2</div><div data-test-id="x">違う</div>',
];
// 印の付いていないチェック欄は入れない (Node 版は、付いているものとして読む。C++ 版はわざと直した)
const block = (kind, inner, more = '') => `<div class="notion-selectable notion-${kind}-block" data-block-id="b"${more}>${inner}</div>`;
const notion = [
  `<title>窓の題名</title><h1 class="notion-page-title-text">ページ &lt;題名&gt;</h1><div data-block-id="0" class="notion-text-block">外</div><div class="notion-page-content">${['header', 'sub_header', 'sub_sub_header', 'quote', 'bulleted_list', 'numbered_list', 'code', 'text', 'unknown'].map((kind) => block(kind, `<div contenteditable="true"> ${kind} の文<br>次 </div><i>外の文</i>`)).join('\n')}${block('text', '編集欄なし')}${block('text', ' ')}${block('divider', 'x')}</div>`,
  `<div placeholder="Untitled">名前</div><main>${block('to_do', '<input type="checkbox" checked>する')}${block('to_do', '<input type="text" checked>違う')}${block('to_do', '<input type="checkbox" checked="">')}${block('text', `親${block('text', '子')}`)}</main>`,
  `${block('bookmark', '<a>x</a><a href="https://a.test/?a&amp;b"><div class="x-bookmark-title-y"> 題 </div><p class="bookmark-description">説明</p><img alt="x"><img src="i.png"></a>')}${block('bookmark', '<a href="">空</a>')}${block('bookmark', '<a href="https://b.test/">x</a>')}<div data-block-id="1">class なし</div>`,
];
const texts = [
  '', ' ', '本文だけ', '<body>体<main>主<article>記事</article></main></body>', '<form><article>隠れた記事</article></form><main>主</main>', '<article><form>x</form>記事<script>y</script></article><article>次</article>',
  '<p>一 行</p><p>二行</p>\n<p> 三 行 </p>', '<DIV>大文字</DIV>の<Div>混ざり</Div>の<div>小文字</div>', 'a<br>b<hr/>c<br/><br/>d', '<ul><li>一</li><li> 二 <b> 三 </b> 四</li></ul>', 'あ<span> </span>い<span>&nbsp;</span>う&nbsp;え&#32;お<i>&#32;</i>か', '<b>x</b>\n<b>y</b>\r\n z \t w', '<pre>  形 <b>の</b>\n  まま </pre>', '<table><tr><td>1</td><td>2</td></tr></table>',
  'marks \\ ` * _ {} [] () # + . ! | ~ - & < > &amp;lt; &lt;b&gt;', '<iframe>x</iframe><object>y</object><template>z</template><noscript>n</noscript>残り', '<article></article><main>空の記事の後</main>', '<h1>題</h1> 続き <h2>題 2</h2>', '\u3000全角\u3000\u3000空白\u3000',
];
const PARTS = [...[...messages, ...notion, ...texts].flatMap((html) => html.match(/<[^>]*>|[^<]+/g) ?? []), '<br>', ' ', '\n', '&nbsp;', '&#32;', '\u3000', '</div>', '</p>', '</b>', '<div>', '<p>', '<P>', '<b>', '<li>', '</li>', '<article>', '</article>', '<main>', '</main>', '<form>', '</form>', '<!-- x -->', '<script>', '</script>'];
const random = makeRandom(20261226);
const mixed = Array.from({ length: 3000 }, () => Array.from({ length: 2 + random.int(25) }, () => random.pick(PARTS)).join(''));
export const pageSamples = [...messages, ...notion, ...texts, ...mixed, '<div>'.repeat(3000) + '深い' + '</div>'.repeat(3000)];
