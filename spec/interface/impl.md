# impl — 実装の覚え書きの API

作ったものの良かった点と悪かった点を残す。仕組みは [feature/implementation-notes.md](../feature/implementation-notes.md)、
表は [data/impl.md](../data/impl.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手)。Chrome の拡張からの書き込みは、出所が違うので断る |
| 使う相手 | [impl.note.create](#implnotecreate) のほかは、リポの中と、手元にあるほかのサービスの写しに、呼ぶ所が無い |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

全部の口が単発。

## impl.note.list

`GET /api/implementation-notes`。単発、副作用なし。新しい順に返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit` | 整数 | 任意 | 既定 100、最大 200。`0` は 0 件、負の数は件数を抑えない。数でないか小数なら 500 になる |
| `offset` | 整数 | 任意 | 既定 0。負の数は 0。数でないか小数なら 500 になる |
| `shareable` | 文字列 | 任意 | `1` か `true` なら共有してよいもの、ほかの値なら共有しないもの。省くと全部 |

応答は `items[]`。一件は [覚え書きの形](#覚え書きの形)。全部の件数は返さない。

## impl.note.create

`POST /api/implementation-notes`。単発、副作用あり。使う相手は `memoria-mcp`。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `title` | 文字列 | 必須 | 空白だけは不可 |
| `product`、`good_points`、`bad_points` | 文字列 | 任意 | 省くと空の文字列 |
| `attachment_type` | 文字列 | 任意 | `github`、`article`、`screenshot`、`video`、`code`、`other`。値は確かめない。空なら `null` |
| `attachment_value` | 文字列 | 任意 | URL、`data:image/...`、コードなど。値は確かめない。空なら `null` |
| `shareable` | 真偽 | 任意 | 既定 `false` |

前後の空白は落とす。応答は 201 と `note` ([覚え書きの形](#覚え書きの形))。無いか空白だけの `title` は `400 title required`。

- 本文の上限は 1 MiB なので、画像を `attachment_value` に入れるなら、元の大きさで 750 KB ほどまでになる。超えると 413。
- 同じ要求を重ねると、2 つできる。

| 入力・状況 | 期待結果 |
|---|---|
| `{"title":"a"}` | 201。`product` は空、`attachment_type` は `null` |
| Chrome の拡張から送る | `403 same-machine access required` |

## impl.note.update

`PATCH /api/implementation-notes/{id}`。単発、副作用あり。来た項目だけを替える。

項目は [impl.note.create](#implnotecreate) と同じ。文字列でない項目と、真偽でない `shareable` は無視する。`title` も空にできる。
替える項目が無ければ、`updated_at` も動かない。

応答は `note`、無ければ `404 not found`。

## impl.note.delete

`DELETE /api/implementation-notes/{id}`。単発、副作用あり。応答は `{ "ok": true }`、無ければ `404 not found`。

### 覚え書きの形

`id`、`product`、`title`、`good_points`、`bad_points`、`attachment_type`、`attachment_value`、`shareable` (0 か 1)、
`shared_at`、`shared_origin`、`created_at`、`updated_at`。

`created_at` と `updated_at` は UTC の `YYYY-MM-DD HH:MM:SS`。`shared_at` と `shared_origin` は、共有の印を付けた古い行にだけ値がある。
C++ の版は書かない。

## C++ の版に無い口

| 口 | 扱い |
|---|---|
| `POST /api/implementation-notes/{id}/share` | 移していない。共有してよいかは `shareable` で表す |
