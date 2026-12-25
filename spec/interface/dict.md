# dict — 用語の辞書と除外語の API

用語と、その説明、出どころ。除外語は、ワードクラウドと語の図に出さない語。仕組みは [feature/dictionary.md](../feature/dictionary.md) と
[feature/stopwords.md](../feature/stopwords.md)、表は [data/dictionary.md](../data/dictionary.md) と [data/stopwords.md](../data/stopwords.md) にある。
ワードクラウドの口は [dig.md](dig.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`既知の端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

### 用語の形

`id`、`term`、`definition`、`notes`、`created_at`、`updated_at`、`owner_user_id`、`owner_user_name`、`shared_at`、`shared_origin`。
`definition` と `notes` は、書いていなければ `null`。終わりの 4 つは共有のための列で、C++ の版は書き込まない。`term` は辞書の中で一つだけになる。

`source_kind` は `cloud`、`dig`、`bookmark` のどれか。`source_id` は、その対象の番号。対象が本当にあるかは確かめない。

## dict.entry.list

`GET /api/dictionary`。単発、副作用なし。用語を、新しく直した順に全部返す。件数の上限は無い。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `q` | 文字列 | 任意 | `term`、`definition`、`notes` の部分一致。`%` と `_` は SQL の `LIKE` の記号として働く |

応答は `items[]`。一件は[用語の形](#用語の形)と、出どころの数の `link_count`。

| 入力・状況 | 期待結果 |
|---|---|
| `q=GPU` | GPU を含む用語が全部返る。同じ語だけが要るときは、受け手が `term` を比べる |

## dict.entry.read

`GET /api/dictionary/{id}`。単発、副作用なし。応答は[用語の形](#用語の形)と、出どころの `links[]` (`source_kind`、`source_id`、`added_at`)。
無ければ `404 not found`。

## dict.entry.create

`POST /api/dictionary`。単発、副作用あり。用語を足す。同じ語がもうあれば、来た説明と覚え書きだけを書き替える。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `term` | 文字列 | 必須 | 前後の空白を除く。空は不可 |
| `definition`、`notes` | 文字列 | 任意 | 文字列でなければ、無いものとして扱う |

応答は `id` と、もうあったかの `existed`。新しく作っても 200。同じ要求を重ねても一つになる。

| エラー | 条件 |
|---|---|
| `400 term required` | `term` が無い、空 |

| 入力・状況 | 期待結果 |
|---|---|
| 辞書にある語を、`term` だけで送る | `existed: true`。説明は変わらない |
| 辞書にある語を、`definition` を付けて送る | 前の説明は、来た説明に替わる |

## dict.entry.upsert

`POST /api/dictionary/upsert-from-source`。単発、副作用あり。[dict.entry.create](#dictentrycreate) と同じことをして、出どころもつなぐ。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `term`、`definition`、`notes` | 文字列 | `term` だけ必須 | [dict.entry.create](#dictentrycreate) と同じ |
| `source_kind` | 文字列 | 必須 | [用語の形](#用語の形) |
| `source_id` | 数 | 必須 | 数に読める文字列も受ける |

応答は [dict.entry.create](#dictentrycreate) と同じ。同じ要求を重ねても一つになる。

| エラー | 条件 |
|---|---|
| `400 term required` | `term` が無い、空 |
| `400 source_kind required` / `source_id required` | 値が違う、数に読めない |

## dict.entry.update

`PATCH /api/dictionary/{id}`。単発、副作用あり。来た項目だけを書き替える。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `term` | 文字列 | 任意 | 前後の空白を除く。空は不可 |
| `definition`、`notes` | 文字列か `null` | 任意 | `null` で消える |

応答は [dict.entry.read](#dictentryread) と同じ。書ける項目が一つも無ければ、何も変えずに今の値を返す。

| エラー | 条件 |
|---|---|
| `404 not found` | 用語が無い |
| `400 term required` | `term` を空にしようとした |
| `409` | `term` を、ほかの用語と同じ語に替えようとした。何も変わらない |

## dict.entry.delete

`DELETE /api/dictionary/{id}`。単発、副作用あり。用語と、その出どころを消す。応答は `{ "ok": true }`。無くても `ok` になる。

## dict.link.add

`POST /api/dictionary/{id}/links`。単発、副作用あり。用語に出どころをつなぐ。同じ要求を重ねても一つになる。

要求は `source_kind` と `source_id` で、どちらも必須。値は [dict.entry.upsert](#dictentryupsert) と同じ。応答は `{ "ok": true }`。

| エラー | 条件 |
|---|---|
| `404 not found` | 用語が無い |
| `400 source_kind must be cloud\|dig\|bookmark` / `source_id required` | 値が違う、数に読めない |

## dict.link.remove

`DELETE /api/dictionary/{id}/links`。単発、副作用あり。`source_kind` と `source_id` は、本文でなく query に書く。
応答は `{ "ok": true }`。つながっていなくても、用語が無くても `ok` になる。

| エラー | 条件 |
|---|---|
| `400 source_kind required` / `source_id required` | query に無い、値が違う |

## stopword.list

`GET /api/stopwords`。単発、副作用なし。応答は `items[]` で、一件は `word`、小文字にした `lower`、`created_at`。新しい順。件数の上限は無い。

## stopword.add

`POST /api/stopwords`。単発、副作用あり。語を、ワードクラウドと語の図に出さないようにする。今ある結果にも、次に見たときから効く。

要求は `word` (文字列、必須、前後の空白を除く)。応答は `ok: true` と `word`。同じ字面の語がもうあれば何もしない。
大文字と小文字だけが違う語は、別の行になる。`word` が無いか空なら `400 word required`。

## stopword.remove

`DELETE /api/stopwords/{word}`。単発、副作用あり。大文字と小文字を区別せずに消す。

応答の `ok` は、消したかどうか。無い語でも 200 で、`ok: false` になる。

path の語は、URL の符号化を二度戻して読む。`%` を含む語は二重に符号化して送る。一重だと、`%` の後ろが 16 進の 2 桁でないときに `400` になる。

| 入力・状況 | 期待結果 |
|---|---|
| 語 `50%` を `50%2525` と書いて送る | 消える |
| 同じ語を `50%25` と書いて送る | 400 |
