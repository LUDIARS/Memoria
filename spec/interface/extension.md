# extension — Chrome の拡張と、外から届く記録の API

拡張がページの種類を見分ける決まり、外のチャットの抜き書き、記録が届いているかを扱う。
仕組みは [feature/extension.md](../feature/extension.md) と [feature/external-chat.md](../feature/external-chat.md)、
表は [data/chat.md](../data/chat.md) と [data/settings.md](../data/settings.md) にある。

`/api/external/personality-features` は、性格の傾向の文書にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`既知の端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

### 拡張が呼ぶ口

拡張は loopback の `http://localhost:5180` を呼ぶ。Chrome は、拡張からの `GET` には `Origin` を付けず、ほかの method には
`Origin: chrome-extension://…` を付ける。そのため、`同じ端末` の口は、ふつうは `GET` だけが通る。下の 5 つの口は、`鍵 bookmark` を付けた拡張にも開けてある
(`app.cpp` の `kExtensionRoutes`)。鍵は、拡張の設定の「ブックマーク取込 token」に、サーバーの `MEMORIA_BOOKMARK_TOKEN` と同じものを一度入れる。
無いか違えば `403 bookmark authorization required`。中継や Tailscale を通ったものは、鍵があっても断る。

| 口 | 条件 | 拡張から | 定義 |
|---|---|---|---|
| `POST /api/bookmark` | `鍵 bookmark` | 鍵を設定すれば通る | [bookmark.md](bookmark.md#bookmarkpagesave) |
| `POST /api/access` | `既知の端末` | 通る | [visit.md](visit.md) |
| `POST /api/tasks`、`POST /api/tasks/categories` | `既知の端末` | 通る | [task.md](task.md) |
| `GET /api/extension/rules` | `同じ端末` | 通る | [extension.rule.read](#extensionruleread) |
| `PUT /api/extension/rules` | `同じ端末` か `鍵 bookmark` | 鍵を設定すれば通る | [extension.rule.update](#extensionruleupdate) |
| `POST /api/notes/from-chat`、`POST /api/notes/from-notion` | `手元の Tabula` に加えて、`同じ端末` か `鍵 bookmark` | 鍵を設定すれば通る | [note.md](note.md) |
| `POST /api/implementation-notes` | `同じ端末` か `鍵 bookmark` | 鍵を設定すれば通る | [impl.md](impl.md) |
| `POST /plugins/furusato-nozei/api/bookmarks` | `同じ端末` か `鍵 bookmark` | 鍵を設定すれば通る | ふるさと納税の文書 |

## extension.rule.read

`GET /api/extension/rules`。単発。拡張が、開いたページに出すボタンを決めるために読む。拡張は 5 分の間、覚えた答えを使う。

| 項目 | 内容 |
|---|---|
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) |
| 使う相手 | `chrome-extension` |
| 副作用 | まだ設定が無いときだけ、既定の決まりを保存する |

応答は [決まりの形](#決まりの形) の全部。保存した値が JSON として読めなければ、既定を返す。

## extension.rule.update

`PUT /api/extension/rules`。単発、副作用あり。種類ごとに、決まりの全部を置き換える。認証と使う相手は [extension.rule.read](#extensionruleread) と同じ。

要求は [決まりの形](#決まりの形) で、全部の種類が任意。応答は、書いた後の全部。

- 省いた種類と、配列でない種類は変えない。空の配列にすると、その種類は空になる。
- 必須の項目が足りない件は、断らずに捨てる。知らない種類は捨てる。
- 読めない本文は、何も変えずに今の決まりを返す。同じ要求を重ねてよい。

| 入力・状況 | 期待結果 |
|---|---|
| `{"shopping_domains":[]}` | 買い物だけが空になり、ほかは残る |
| 拡張の設定の画面から、鍵を入れて保存する | 200 |
| 鍵を入れずに保存する | `403 bookmark authorization required` |

### 決まりの形

| 種類 | 一件の必須の項目 | そのほかの項目 |
|---|---|---|
| `chat_domains[]` | `host` (文字列)、`source` (`chatgpt`、`claude`、`gemini`) | `enabled` |
| `impl_rules[]` | `host_pattern` (文字列)、`keywords` (配列) | `label`、`enabled` |
| `shopping_domains[]` | `host` | `label`、`enabled` |
| `notion_domains[]` | `host` | `enabled` |
| `furusato_domains[]` | `host` | `label`、`enabled` |

そのほかの項目は、書かれたまま残る。値の形は確かめない。

## extension.status.read

`GET /api/extension/status`。単発、副作用なし。拡張からの知らせが届いているかを返す。

| 応答 | 型 | 内容 |
|---|---|---|
| `configured` | 真偽 | 24 時間のうちに知らせがあったか |
| `active` | 真偽 | 5 分のうちに知らせがあったか |
| `last_seen` | 文字列か `null` | 最後の知らせの時刻 (UTC の ISO)。一度も無ければ `null` |
| `age_ms` | 整数 | 最後の知らせからの時間。一度も無ければ、項目が無い |

## chat.message.add

`POST /api/external-chat/messages`。単発、副作用あり。外のチャットの発言を一つ残す。使う相手は `browser` と `memoria-mcp`。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `content` | 文字列 | 必須 | 空白だけは不可。前後の空白は除く |
| `source` | 文字列 | 任意 | 出どころの名前。空なら `unknown` |
| `conversation_id`、`role` | 文字列 | 任意 | 文字列でなければ `null` |
| `metadata` | オブジェクトか配列 | 任意 | JSON のまま残す。ほかの型なら捨てる |

応答は `201` と `{ "id": <番号> }`。`content` が無ければ `400 content required`。

同じ要求を重ねると、二つになる。送り直す前に一覧を読む。

## chat.message.list

`GET /api/external-chat/messages`。単発、副作用なし。届いた時刻の新しい順に返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `source` | 文字列 | 任意 | この出どころだけ |
| `limit` | 整数 | 任意 | 既定 100、最大 200 |
| `offset` | 整数 | 任意 | 既定 0 |

応答は `items[]`。一件は `id`、`source`、`conversation_id`、`role`、`content`、`metadata_json` (JSON の文字列か `null`)、`received_at` (UTC)。

| 入力・状況 | 期待結果 |
|---|---|
| `limit=1000` | 200 件まで |

## source.stats.read

`GET /api/external/stats`。単発、副作用なし。外から届く記録が続いているかを返す。画面は `location` だけを使う。

| 応答 | 型 | 内容 |
|---|---|---|
| `location` | オブジェクト | 位置の記録。`configured` は、受け口の鍵があるか |
| `dns` | オブジェクト | 名前の問い合わせの記録。`configured` は、7 日のうちに届いているか。C++ の版にはこの記録を受ける口が無いので、前の版で届いたものだけが数に入る |

どちらも `active` (24 時間のうちに届いたか)、`count_24h`、`count_7d`、`device_count` (7 日の端末の数)、`latest` (最後の時刻か `null`) を持つ。
`dns` は `recent[]` (20 件まで。`visited_at`、`domain`、`device_label`、`device_os`、`source`) も持つ。

`location` の数は、日付の変わり目からの記録も含むので、24 時間と 7 日より最大 1 日分多くなる。

## C++ の版に無い口

無い。TS の版の口は、全部ある。`/api/visits/external` と `/api/visits/external/stats` は [visit.md](visit.md) にある。
