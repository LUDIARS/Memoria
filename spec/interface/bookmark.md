# bookmark — ブックマークの API

ページの URL、保存した HTML、AI の要約、メモを一つの行に持つ。仕組みは [feature/bookmark.md](../feature/bookmark.md)、
表は [data/bookmark.md](../data/bookmark.md) にある。要約と保存した HTML の守り方は [security-boundaries.md](security-boundaries.md) にある。

`/api/bookmarks/{id}/reparse` は [note.md](note.md)、`/api/bookmarks/{id}/wordcloud` は [dig.md](dig.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`既知の端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

`id` は整数。読めない `id` は、行が無いときと同じになる。

### 状態

`status` は、要約の仕事の具合を示す。ページの保存は、行ができた時点で終わっている。

| `status` | 意味 | 埋まる項目 |
|---|---|---|
| `pending` | 要約を待っているか、作っている途中 | 前の要約があれば `summary` |
| `done` | 要約ができたか、取り込みで入ったか、自動の要約を切っている | `summary` と `categories`。取り込みで入ったものは書いてあった分だけ、自動の要約を切っているものは空 |
| `error` | 要約に失敗した | `error` (500 字まで)。前の `summary` と `categories` は残る |

| 現在状態 | 操作・事前条件 | 処理と副作用 | 遷移先 | 応答・エラー | 再実行・復旧 |
|---|---|---|---|---|---|
| 行が無い | [送る](#bookmarkpagesave)、[URL から保存](#bookmarkurlsave) | HTML のファイルと行を作り、要約を列に積む | `pending` → `done` か `error` | `queued: true` | 可。同じ URL は `duplicate` |
| 行が無い | [取り込む](#bookmarkbundleimport) | 行を作る。要約は積まない | `done` | 件数 | 可。同じ URL は飛ばす |
| どれでも | [要約を作り直す](#bookmarksummarygenerate)。HTML のファイルがある | 列に積む。できると、分類も新しいものに置き換わる | `pending` → `done` か `error` | `queued: true` | 可。重ねると、もう一度作る |
| どれでも | [直す](#bookmarkitemupdate) | メモと分類を替える | 変更なし | 行 | 可。同じ値になる |
| どれでも | [消す](#bookmarkitemdelete) | 行、分類、アクセスの記録、ワードクラウド、HTML のファイルを消す | 行が無い | `ok: true` | 可。無くても `ok` |
| `pending` | 本体が再起動 | `pending` の行を全部、古い順に積み直す。自動の要約を切っていても積む | `done` か `error` | - | 自動で続く |

## bookmark.page.save

`POST /api/bookmark`。単発、副作用あり。Chrome の拡張が、開いているページの HTML をそのまま送って保存する。

| 項目 | 内容 |
|---|---|
| 認証と認可 | [`鍵 bookmark`](common.md#来てよい相手)。拡張は `Origin` が違うので、鍵が要る |
| 使う相手 | `chrome-extension` |
| 大きさ | 本文は 4 MiB まで |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `url` | 文字列 | 必須 | 形は確かめない |
| `html` | 文字列 | 必須 | 空でもよい |
| `title` | 文字列 | 任意 | 500 字まで残す。文字列でなければ `url` を使う |

| 応答 | 型 | 内容 |
|---|---|---|
| `id` | 整数 | 保存した行か、前からある行 |
| `duplicate` | 真偽 | 同じ URL がもうあったときだけ `true`。HTML は替えず、アクセスを 1 回足す |
| `queued`、`queueDepth` | 真偽、整数 | 新しく保存したときだけ。`queueDepth` は要約の列の長さ。自動の要約を切っていて積まないときは `queued` が `false` |

裏で [要約](#bookmarksummarygenerate) を積む。ページの題名、説明、画像の番地は、送られた HTML から読んで覚える。

| エラー | 条件 |
|---|---|
| `400 html, url, title required` | 本文が読めない、`html` か `url` が文字列でない |

| 入力・状況 | 期待結果 |
|---|---|
| 同じ URL を 2 回送る | 2 回目は `duplicate: true`。行は一つで、`access_count` は 2 |
| 拡張が鍵を付けずに送る | `403 bookmark authorization required` |
| 自動の要約を切っている | 保存され、`status` は `done`、`summary` は `null`。後から [要約](#bookmarksummarygenerate) を頼める |

## bookmark.url.save

URL の先のページを取り、保存する。

| 項目 | 内容 |
|---|---|
| 目的 | 画面と Discord の Bot が、URL だけでブックマークを足す |
| 口 | `POST /api/bookmarks/from-url`。[チェーン](chain.md) |
| 認証と認可 | [`鍵 bookmark`](common.md#来てよい相手) |
| 副作用 | 外のページを取り、HTML のファイルと行を作る。自動の要約を切っていなければ、裏で要約を積む |
| 使う相手 | `browser`、本体の中の Discord の Bot |
| `timeoutMs` | 35000。取得 30 秒に、保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 同じ URL は 1 つで、二つ目は[相乗り](common.md#相乗り)する。全体では 4 つまで。超えたら `CHAIN_BUSY` |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `url` | 文字列 | 必須 | 前後の空白を除いて `http://` か `https://` で始まる。大文字でもよい |

### 保存のチェーンの形

```text
bookmark-from-url
├─ page                    ページの取得
└─ saved    after page     ファイルと行を作る
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `page` | - | 必須 | `title:文字列, bytes:整数` | `page-unavailable` (再試行可、`none`)、`unsupported-content` (再試行不可、`none`) | 外のサイト | 数秒、上限 30 秒 |
| `saved` | `page` | 必須 | `id:整数, duplicate:真偽` | `storage-failed` (再試行可、`none`) | 自分 (DB、ファイル) | 1 秒、上限 5 秒 |

- 深さは 2、単位は最大 3。取得の決まり (行き先の検査、転送 5 回、4 MiB) は [security-boundaries.md](security-boundaries.md#取得と表示) にある。
- 同じ URL がもうあれば、単位を足さずに根だけで `succeeded` にする。アクセスの回数は変えない。
- 要約は、この口が終わった後に列で動く。自動の要約を切っていれば積まない。

### 保存の応答とエラー

成功の `data` は `id`、`title`、`duplicate`。`pending` の間は入れない。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `url` が無いか、`http(s)` でない | 要求を直す |
| `CHAIN_BUSY` | 1 | 4 つを超えた | 時間を置いて出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| 1 秒以内に取れるページ | `succeeded` の応答一つ |
| 遅いページ | 1 秒で `pending`。保存が終わると push で終端が届く |
| PDF の URL | `page` は `unsupported-content` で `failed`、`saved` は `skipped`、根は `failed` |

### 保存の切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、終わるまで答えない。新しい行なら `201` と `id`、`title`、`queued`、`queueDepth`、もうあれば `200` と `duplicate`、`id` |
| 今のエラー | `400 url (http/https) required`、`502 fetch / save failed: <理由>` |
| 今の相手 | 画面 (`ui/bookmarks/screens.cpp`)、Discord の Bot (`discord/own_api.cpp`。300 秒待つ) |
| 変わったこと | チェーンでは、遅いページでもすぐに答えが返る。同時に頼んだ同じ URL を、2 回取りに行かない |
| 並べて動かす間 | 両方が新しい口に替わるまで今の応答を残す |

## bookmark.item.list

`GET /api/bookmarks`。単発、副作用なし。ブックマークを頁に分けて返す。使う相手は `browser` と `memoria-mcp`。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `category` | 文字列 | 任意 | この分類を持つもの。同じ文字だけ |
| `q` | 文字列 | 任意 | 題名、URL、要約のどれかに含むもの。`%` と `_` は、どの文字にも当たる印として働く。メモは探さない |
| `sort` | 文字列 | 任意 | `created_desc` (既定)、`created_asc`、`accessed_desc`、`accessed_asc`、`title_asc` |
| `limit` | 数 | 任意 | 既定 50、1〜200 |
| `offset` | 数 | 任意 | 0 以上。既定 0 |

応答は `items[]` ([行の形](#行の形))、`total` (絞り込んだ後の全部の数)、`limit`、`offset`。

`accessed_desc` と `accessed_asc` は、開いたことの無いものを保存した時刻で並べる。

| 入力・状況 | 期待結果 |
|---|---|
| `limit=1000` | 200 件まで。`limit` も 200 |
| `limit` を付けない | 新しい 50 件だけ。全部を探すには `q` か `offset` を使う |

## bookmark.item.read

`GET /api/bookmarks/{id}`。単発、副作用なし。使う相手は `browser` と `memoria-mcp`。

応答は [行の形](#行の形) と `wordcloud`。`wordcloud` は、この記事から作った最新のでき上がったワードクラウドで、無ければ `null`。
無い `id` は `404 not found`。

### 行の形

| 項目 | 型 | 内容 |
|---|---|---|
| `id` | 整数 | |
| `url`、`title`、`memo` | 文字列 | |
| `html_path` | 文字列 | 保存した HTML のファイルの名前。無ければ空 |
| `status`、`summary`、`error` | 文字列か `null` | [状態](#状態) |
| `categories` | 文字列の配列 | 名前の順 |
| `created_at`、`updated_at` | 文字列 | UTC |
| `last_accessed_at` | 文字列か `null` | 開いていなければ `null` |
| `access_count` | 整数 | 保存したときに 1 回と数える |
| `owner_user_id`、`owner_user_name`、`shared_at`、`shared_origin` | 文字列か `null` | 前の版の共有で付いたもの。C++ の版は書かない |

## bookmark.item.update

`PATCH /api/bookmarks/{id}`。単発、副作用あり。メモと分類を置き換える。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `memo` | 文字列 | 任意 | メモの全体。文字列でなければ変えない |
| `categories` | 配列 | 任意 | 分類の全体。空白だけのものと重なりは捨てる。配列でなければ変えない |

応答は書いた後の [行](#行の形)。無い `id` は `404 not found`。同じ要求を重ねてよい。

直した分類は、[要約を作り直す](#bookmarksummarygenerate) と置き換わる。

## bookmark.item.delete

`DELETE /api/bookmarks/{id}`。単発、副作用あり。行と HTML のファイルを消す。分類、アクセスの記録、この記事のワードクラウドも消える。

応答は `{ "ok": true }`。無い `id` でも `ok` になる。同じ要求を重ねてよい。

## bookmark.page.read

`GET /api/bookmarks/{id}/html`。単発、副作用なし。保存した HTML を、動かない形で返す。使う相手は `browser` と `memoria-mcp`。

応答は `text/html`。付ける頭は [security-boundaries.md](security-boundaries.md#取得と表示) に従い、`cache-control: no-store` も付ける。

| エラー | 条件 |
|---|---|
| `404` と文字の `not found` | 行が無い |
| `404` と文字の `html missing` | ファイルが無い |

## bookmark.access.list

`GET /api/bookmarks/{id}/accesses`。単発、副作用なし。応答は `items[]` で、新しい順に 50 件まで。一件は `id` と `accessed_at` (UTC)。
無い `id` は、空の `items` になる。

## bookmark.summary.generate

保存した HTML から、要約と分類を作り直す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、要約の失敗したものや古いものを作り直させる |
| 口 | `POST /api/bookmarks/{id}/resummarize`。[チェーン](chain.md) |
| 認証と認可 | [`鍵 bookmark`](common.md#来てよい相手)。`Content-Type` は問わない |
| 副作用 | 行を `pending` にし、できた要約と分類で置き換える。LLM を呼ぶ。5 件か 5 分ごとに、端末へ通知を送る |
| `timeoutMs` | 760000。1 件 190 秒 (LLM の 180 秒と、読み書きの分) に、前の 3 件を待つ分を足した |
| `durable` | `true` |
| 同時に進める数 | 同じ `id` は 1 つで、二つ目は[相乗り](common.md#相乗り)する。全体では 1 つずつ動かし、待ちは 3 つまで。超えたら `CHAIN_BUSY` |

要求は path の `id` だけ。本文は読まない。
取り消すと、前の要約があれば `status` を `done` に戻し、無ければ `error` (「要約を取り消しました」) にする。

### 要約のチェーンの形

```text
bookmark-summary
├─ text                     HTML から本文を取り出す
└─ summary    after text    要約と分類を書く (LLM)
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `text` | - | 必須 | `characters:整数` | `page-missing` (再試行不可、`none`) | 自分 (ファイル) | 1 秒、上限 5 秒 |
| `summary` | `text` | 必須 | `summary:文字列, categories:文字列[]` | `llm-failed` (再試行可、`none`)、`llm-budget` (再試行可、`none`) | LLM (`summarize`) | 上限 180 秒 |

- 深さは 2、単位は最大 3。LLM に渡す本文は 30000 字、分類は 5 個まで。
- `llm-budget` は、[要約の枠](security-boundaries.md#要約の実行) (1 分に 10 回など) を超えたとき。

### 要約の応答とエラー

成功の `data` は `id`、`summary`、`categories`。`pending` の間は入れない。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_NOT_FOUND` | 0 | 行か HTML のファイルが無い | 一覧を読み直す |
| `CHAIN_BUSY` | 1 | 待ちが 3 つを超えた | 時間を置いて出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| LLM が 1 秒以内に答える | `succeeded` の応答一つ |
| ふだんのページ | 1 秒で `pending`。要約ができると push で終端が届く |
| LLM が時間切れ | `summary` は `failed`、根は `failed`。行の `status` は `error` |

### 要約の切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、`{ "ok": true, "queued": true, "queueDepth": n }` をすぐ返す。行が無ければ `404 not found`、ファイルが無ければ `404 html file missing` |
| 今の相手 | 画面 (`ui/bookmarks/detail_view.cpp`)。4 秒ごとに読み直して `status` を見る |
| 変わったこと | チェーンでは、終わりが push で届き、二重に頼んでも一つになる。取り消せる |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## bookmark.bundle.export

`POST /api/export`。単発、副作用なし。ブックマークを、よその Memoria へ持っていける形で返す。

| 項目 | 内容 |
|---|---|
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `ids` | 配列 | 任意 | この順に返す。無い `id` は飛ばす。配列でなければ全部 |
| `includeHtml` | 真偽 | 任意 | 既定 `true`。真偽でなければ `true` |

応答は `version` (1)、`exported_at` (UTC の ISO)、`bookmarks[]`。一件は `url`、`title`、`summary`、`memo`、`categories`、`created_at`、
`last_accessed_at`、`access_count` と、`includeHtml` のときの `html` (ファイルが無ければ `null`)。

応答の大きさに上限は無い。全部を HTML 付きで書き出すと、[取り込みの上限](#bookmarkbundleimport)を超えることがある。

| 入力・状況 | 期待結果 |
|---|---|
| `{"ids":[3,1]}` | 3、1 の順の 2 件 |
| 本文なし | HTML 付きの全部 |

## bookmark.bundle.import

`POST /api/import`。単発、副作用あり。書き出したものを足す。使う LLM は無い。

| 項目 | 内容 |
|---|---|
| 認証と認可 | [`同じ端末`](common.md#来てよい相手)。本文を読む前に確かめる |
| 大きさ | 本文は 256 MiB まで |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `bookmarks[]` | 配列 | 必須 | 書き出したときの形。`url` が空の件は、数えずに飛ばす |

使うのは `url`、`title`、`summary`、`memo`、`categories`、`html`。書き出した時刻とアクセスの回数は使わず、取り込んだ時刻と 0 回になる。
入った行は、要約が無くても `done` になる。

応答は `imported` (足した数)、`skipped` (同じ URL がもうあった数)、`ids[]` (足した行)。

| エラー | 条件 |
|---|---|
| `400 bookmarks[] required` | 本文が読めない、`bookmarks` が配列でない |

一件ずつ書く。途中で失敗すると `500` になり、それまでの分は残る。同じ要求を重ねても、同じ URL は一つになる。送り直してよい。

| 入力・状況 | 期待結果 |
|---|---|
| 同じファイルを 2 回取り込む | 2 回目は `imported` が 0 |

## share.url.save

`GET /share`。単発、副作用あり。スマホの共有から届いた URL を、裏で保存する。

| 項目 | 内容 |
|---|---|
| 認証と認可 | [`同じ端末`](common.md#来てよい相手)。Tailscale の名前 (`*.ts.net`) では通らない |
| 使う相手 | `browser` (画面の `manifest.webmanifest` の共有先)、iOS のショートカット |

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `url` | 文字列 | 任意 | `http(s)` で始まれば、これを使う |
| `text`、`title` | 文字列 | 任意 | `url` が使えなければ、`text`、`title` の順に、文の中の初めの URL を探す。後ろに続く句読点は外す |

応答は `303`。URL が見つかれば `/?share=ok&u=<URL>`、無ければ `/?share=invalid` へ移す。

`share=ok` は、保存を頼んだことだけを示す。取得と保存は裏で動き、同時に 2 つ、待ちは 3 つまで。
失敗、待ちの上限、再起動で失われたことは、記録にだけ残る。同じ URL がもうあれば、何も足さない。

| 入力・状況 | 期待結果 |
|---|---|
| `?text=見て https://a.test/x。` | 文の中の URL を保存する |
| `?title=メモ` | `/?share=invalid` |

## C++ の版に無い口

無い。TS の版の口は、全部ある。
