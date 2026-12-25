# books — 本棚の API

読んだ本、見つけた新刊、薦める本を持つ。仕組みは [feature/books.md](../feature/books.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

- `id` は 1 以上の整数。形が違えば `400` で、`invalid book id`、`invalid release id`、`invalid suggestion id` のどれかになる。
- 値の形が違うときは `400` で、`error` のほかに `issues[]` (`code`、`path`、`message`) が付く。字数は、絵文字も 1 字と数える。
- 時刻は UTC の ISO。`publishedOn` と `readOn` は、書かれたままの文字で、形は確かめない。
- 今の版では、外の相手を待つ口も、終わるまで答えない。本体が止まるときは `503 stopping` になる。

## book.item.list

`GET /api/books`。単発、副作用なし。評価の高い順、読んだ日の新しい順に返す。評価の無い本は最後になる。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `minRating` | 整数 | 任意 | 1〜5。この評価からの本だけ |
| `q` | 文字列 | 任意 | 200 字まで。題名、著者、感想、札のどれかに含むもの |
| `tag` | 文字列 | 任意 | 40 字まで。この札を持つもの |
| `limit` | 整数 | 任意 | 1〜1000。既定 200 |
| `offset` | 整数 | 任意 | 0〜1000000。既定 0 |

応答は `books[]` ([本の形](#本の形)) と `counts`。`counts` は棚の全部の数で、`total`、`favorites` (評価 4 から)、`rated` (評価のあるもの)。

| 入力・状況 | 期待結果 |
|---|---|
| `limit=0` | `400 invalid books query` |

## book.item.add

`POST /api/books`。単発、副作用あり。本を 1 冊足す。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `title` | 文字列 | 必須 | 1〜300 字 |
| `isbn13` | 文字列か `null` | 任意 | 20 字まで。13 桁にそろえる。ISBN として読めなければ `null` になる |
| `asin`、`publishedOn`、`readOn` | 文字列か `null` | 任意 | 20 字まで |
| `authors[]` | 文字列の配列 | 任意 | 20 個まで、1 つ 1〜120 字 |
| `publisher`、`series` | 文字列か `null` | 任意 | 120 字、200 字まで |
| `rating` | 整数か `null` | 任意 | 1〜5 |
| `review` | 文字列か `null` | 任意 | 4000 字まで |
| `tags[]` | 文字列の配列 | 任意 | 20 個まで、1 つ 1〜40 字 |
| `coverUrl` | 文字列か `null` | 任意 | 500 字まで。`http(s)` で、名前とパスワードを含まない URL |
| `source` | 文字列 | 任意 | `google_books`、`openbd`、`ndl`、`rakuten`、`manual` (既定)、`import`、`llm_inferred` |

応答は `201` と `book` ([本の形](#本の形))。

| エラー | 条件 |
|---|---|
| `400 invalid book` | 形が違う |
| `409` | 同じ `isbn13` の本がもうある |

同じ要求を重ねると、`isbn13` の無い本は二つになる。送り直す前に一覧を読む。

## book.item.update

`PATCH /api/books/{id}`。単発、副作用あり。書いた項目だけを替える。

要求は [book.item.add](#bookitemadd) と同じで、全部が任意。`source` は無視する。応答は `book`。

| エラー | 条件 |
|---|---|
| `400 invalid patch` | 形が違う |
| `404 book not found` | 本が無い |
| `409` | 別の本と同じ `isbn13` にした |

## book.item.delete

`DELETE /api/books/{id}`。単発、副作用あり。応答は `{ "ok": true }`、無ければ `404 book not found`。

### 本の形

`id`、`isbn13`、`asin`、`title`、`authors[]`、`publisher`、`series`、`publishedOn`、`rating`、`review`、`tags[]`、`readOn`、`coverUrl`、
`source`、`createdAt`、`updatedAt`。無い値は `null`、並びは空の配列になる。

## book.bibliography.lookup

題名と著者から、本の書誌 (著者、ISBN、出版社など) を探す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、本を足すときに題名の残りの項目を埋める |
| 口 | `POST /api/books/lookup`。チェーン |
| 副作用 | なし。題名と著者を、外の書誌の相手と LLM へ送る |
| `timeoutMs` | 245000。Google 30 秒、国会図書館 30 秒、LLM と裏取り 150 秒、書影 30 秒に、まとめる分を足した |
| `durable` | `false` |
| 同時に進める数 | 2 つまで。超えたら `CHAIN_BUSY` |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `query` | 文字列 | 必須 | 題名。1〜200 字 |
| `author` | 文字列 | 任意 | 1〜120 字 |

### 書誌のチェーンの形

```text
book-lookup
├─ search                         候補を探す
│  ├─ google                      Google Books
│  ├─ ndl         after google    国会図書館。候補が無いときだけ足す
│  └─ guess       after ndl       LLM に聞き、ISBN を openBD で確かめる。候補が無いときだけ足す
└─ covers         after search    openBD で書影などを補う。候補が無ければ、聞かずに 0 件
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `search` | - | 必須 | `candidates:整数` | なし。子が全部失敗しても、0 件で `succeeded` | 自分 | 子による |
| `google` | - | 任意 | `candidates:整数` | `source-unavailable` (再試行可、`none`) | Google Books の API | 数秒、上限 30 秒 |
| `ndl` | `google` | 任意 | 同上 | 同上 | 国会図書館サーチ | 数秒、上限 30 秒 |
| `guess` | `ndl` | 任意 | 同上 | `llm-failed` (再試行可、`none`) | LLM (`book_bib_lookup`)、openBD | 上限 150 秒 |
| `covers` | `search` | 任意 | `filled:整数` | `source-unavailable` (再試行可、`none`) | openBD | 1 秒、上限 30 秒 |

深さは 3、単位は最大 6。使わない設定の相手は単位を足さず、次の単位の `after` は、その前にある単位を指す。

### 書誌の応答とエラー

成功の `data` は次の形。`pending` の間は入れない。

| 応答 | 型 | 内容 |
|---|---|---|
| `candidates[]` | 配列 | [候補の形](#候補の形)。10 件まで。同じ題名は一つにする |
| `match` | オブジェクトか `null` | 題名が同じか、続きの部分だけが違う候補。無ければ `null` |
| `warning` | 文字列か `null` | 答えなかった相手の名前を並べた文 |

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `query` か `author` の形が違う | 要求を直す |
| `CHAIN_BUSY` | 1 | 2 つを超えた | 時間を置いて出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| Google が 1 秒以内に答える | `succeeded` の応答一つ |
| Google に候補が無い | 1 秒で `pending`。`ndl` が足され、終わると push で終端が届く |
| 全部の相手が失敗 | 根は `succeeded`。`candidates` は空、`warning` に相手の名前 |

切り替え: `ctx` が無ければ、終わるまで答えず、`200` で上の `data` を返す。形が違えば `400 検索語を1〜200文字で入力してください`。
相手は画面 (`ui/books/screens.cpp`) だけ。途中で `pending` を返すので、画面は待たずに登録を続けられる。画面が替わるまで今の応答を残す。

### 候補の形

`isbn13`、`title`、`authors[]`、`publisher`、`series`、`publishedOn`、`coverUrl`、`url`、`source`、`rating`、`ratingCount`、`salesRank`。
無い値は `null`。チェーンの封筒は小数を運べないので、`ctx` を付けたときの `rating` は文字列 (`"4.5"`) になる。`source` が `llm_inferred` のものは、LLM の答えから作った。

## book.bibliography.fill

1 冊の書誌を引き直し、空いている項目だけを埋める。

| 項目 | 内容 |
|---|---|
| 目的 | 題名だけで入った本に、著者や ISBN を足す |
| 口 | `POST /api/books/{id}/enrich`。チェーン |
| 使う相手 | リポの中に、呼ぶ側は無い |
| 副作用 | 著者、`isbn13`、出版社、シリーズ、発売日、書影の空いている所を埋める。題名、評価、感想、読んだ日は変えない |
| `timeoutMs` | 250000。[book.bibliography.lookup](#bookbibliographylookup) に、保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 同じ `id` は 1 つで、二つ目は[相乗り](common.md#相乗り)する。全体では 2 つまで。超えたら `CHAIN_BUSY` |

要求は path の `id` だけ。

```text
book-fill
├─ search                         book.bibliography.lookup と同じ子を持つ
├─ covers         after search    同上
└─ saved          after covers    空いている項目に書く
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `search`、`covers` | - / `search` | 必須 / 任意 | [lookup の表](#書誌のチェーンの形)と同じ | 同じ | 同じ | 合わせて上限 240 秒 |
| `saved` | `covers` | 必須 | `filled:文字列[]` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |

深さは 3、単位は最大 7。候補が無くても `covers` は 0 件で `succeeded` にする。題名の合う候補が無ければ、何も埋めずに `succeeded` になる。

聞いている間に本が消えると、根は `book-missing` (再試行不可) で `failed` になる。

成功の `data` は `result` と `book`。`result` は `id`、`title`、`filled[]` (埋めた項目の日本語の名前)、`warning`。
聞いている間に題名を直された本には、何も書かない。拒否の `code` は `MEMORIA_INVALID_ARGUMENT` (`id` の形)、`MEMORIA_NOT_FOUND` (本が無い)、`CHAIN_BUSY`。

| 入力・状況 | 期待結果 |
|---|---|
| 1 秒以内に見つかる | `succeeded` の応答一つ |
| LLM まで聞く本 | 1 秒で `pending`。`saved` の後に push で終端が届く |
| `google` が失敗し、`ndl` が見つける | 根は `succeeded`。`warning` に `Google Books` |

切り替え: `ctx` が無ければ、終わるまで答えず、`200` で上の `data` を返す。無い本は `404 book not found`。見つけた `isbn13` が別の本のものなら、ISBN だけは入れない。

## book.bibliography.backfill

著者も ISBN も無い本を、まとめて補う。

| 項目 | 内容 |
|---|---|
| 目的 | 画面の「書誌を補完」が、題名だけの本を減らす |
| 口 | `POST /api/books/enrich-missing`。チェーン |
| 副作用 | [book.bibliography.fill](#bookbibliographyfill) と同じことを、直した時刻の古い本から 20 冊までにする |
| `timeoutMs` | 1260000。5 冊の束の 250 秒 × 5 に、選ぶ分を足した |
| `durable` | `true` |
| 同時に進める数 | 1 つ。二つ目は[相乗り](common.md#相乗り)する |

要求の本文は読まない。

```text
book-backfill
└─ books  × 束の数 (4)    1 冊ずつ補う。束どうしは並列
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `books` (`key` は束の番号、1 束 5 冊まで) | - | 任意 | `targets:整数, filled:整数, failed:整数` | `source-unavailable` (再試行可、`partial`) | 書誌の相手、LLM、自分 (DB) | 上限 1250 秒 |

深さは 2、単位は最大 5。1 冊の失敗では束を止めず、`failed` に数える。

成功の `data` は `result`。`targets` (選んだ数) と `results[]` ([book.bibliography.fill](#bookbibliographyfill) の `result` と同じ形)。

| 入力・状況 | 期待結果 |
|---|---|
| 補う本が無い | `succeeded` の応答一つ。`targets` は 0 |
| 20 冊ある | 1 秒で `pending`。束ごとに結果が届き、最後に push で終端が届く |
| 1 束が失敗 | その束は `failed`、根は `succeeded`。残りの本は埋まる |

切り替え: `ctx` が無ければ、20 冊を順に全部調べ終わるまで答えない。最長は 20 × 240 秒になる。もう動いていれば `409 書誌の補完が実行中です`。
相手は画面 (`ui/books/screens.cpp`) だけ。画面が替わるまで今の応答を残す。

## book.release.list

`GET /api/books/new-releases`。単発、副作用なし。見つけた新刊と、見張っている著者とシリーズを返す。

| 応答 | 型 | 内容 |
|---|---|---|
| `newReleases[]` | 配列 | 隠していない新刊。発売日の新しい順に 100 件まで。[新刊の形](#新刊の形) |
| `watchTargets[]` | 配列 | `kind` (`author` か `series`)、`value`、`bookCount`、`topRating`。評価の高い本から、読むたびに作る |

### 新刊の形

`id`、`watchKind`、`watchValue`、`isbn13`、`title`、`authors[]`、`publisher`、`publishedOn`、`url`、`coverUrl`、`source`、`foundAt`、
`notifiedAt` (Discord で知らせた時刻)、`dismissedAt`。まだのものは `null`。

## book.release.check

見張っている著者とシリーズの新刊を、今すぐ探す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面と Discord の Bot が、週に 1 度の巡回を待たずに探す |
| 口 | `POST /api/books/new-releases/check`。チェーン |
| 副作用 | 見つけた新刊を足す。同じ見張りの同じ題名は一つになる |
| `timeoutMs` | 3610000。10 件の束の 900 秒を、3 束ずつ 4 回に、選ぶ分を足した |
| `durable` | `true` |
| 同時に進める数 | 1 つ。[book.weekly.run](#bookweeklyrun) と合わせて数える。二つ目は[相乗り](common.md#相乗り)する |

要求の本文は読まない。

### 新刊のチェーンの形

```text
book-releases
└─ targets  × 束の数 (10)    著者とシリーズごとに、使う相手へ聞く。同時に進めるのは 3 束まで
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `targets` (`key` は束の番号、1 束 10 件まで) | - | 任意 | `checked:整数, found:整数, errors:文字列[]` | `source-unavailable` (再試行可、`partial`) | 国会図書館、Google Books、楽天、openBD、自分 (DB) | 1 件の上限 90 秒、束で 900 秒 |

深さは 2、単位は最大 11。見張りは設定で 100 件まで。1 件の失敗では束を止めず、`errors` に残す。

成功の `data` は `result`。

| 応答 | 型 | 内容 |
|---|---|---|
| `checkedTargets` | 整数 | 調べた著者とシリーズの数 |
| `found[]` | 配列 | 今回初めて見つけたもの。[新刊の形](#新刊の形) |
| `errors[]` | 文字列の配列 | 答えなかった相手と理由 |
| `ranAt` | 文字列 | 始めた時刻 |

| 入力・状況 | 期待結果 |
|---|---|
| 見張りが無い | `succeeded` の応答一つ。`checkedTargets` は 0 |
| 30 件の見張り | 1 秒で `pending`。3 束の結果が順に届き、push で終端が届く |
| 1 束が失敗 | その束は `failed`、根は `succeeded`。ほかの束の新刊は残る |

切り替え: `ctx` が無ければ、見張りを 1 件ずつ全部調べ終わるまで答えない。もう動いていれば `409 新刊チェックが実行中です`。
相手は画面 (`ui/books/screens.cpp`)。Discord の Bot は、口を通らずに同じ仕事を呼ぶ。画面が替わるまで今の応答を残す。

## book.release.dismiss

`POST /api/books/new-releases/{id}/dismiss`。単発、副作用あり。新刊を一覧から隠し、まだなら Discord でも知らせない。
応答は `{ "ok": true }`、無ければ `404 not found`。同じ要求を重ねてよい。

## book.suggestion.list

`GET /api/books/suggestions`。単発、副作用なし。応答は `suggestions[]` ([薦めの形](#薦めの形)) で、点の高い順に 50 件まで。

### 薦めの形

`id`、`isbn13`、`title`、`authors[]`、`publisher`、`publishedOn`、`url`、`coverUrl`、`origin` (`llm`、`rakuten_ranking`、`google_rating`)、
`reason`、`rating`、`ratingCount`、`salesRank`、`score`、`generatedAt`、`dismissedAt`。`ctx` を付けたときの `rating` と `score` は文字列になる。

## book.suggestion.refresh

読んだ本の傾向から、薦める本を作り直す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面と Discord の Bot が、次に読む本の候補を作らせる |
| 口 | `POST /api/books/suggestions/refresh`。チェーン |
| 副作用 | 隠していない候補を全部入れ替える。本の題名、著者、評価、札、感想の初めの 80 字を LLM へ送る |
| `timeoutMs` | 900000。LLM 240 秒、確かめ 300 秒を 2 回、書影 30 秒に、保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 1 つ。二つ目は[相乗り](common.md#相乗り)する |

要求の本文は読まない。

### 薦めのチェーンの形

```text
book-suggestions
├─ sources                          候補を集める
│  ├─ llm                           ┐
│  │  ├─ proposals                  │ LLM が本を挙げる
│  │  └─ checked × 束の数 (6)       │ 並列   after proposals。本当にある本かを、3 束ずつ確かめる
│  ├─ rakuten                       │ 好きな著者と札の売れ筋
│  └─ google                        ┘ 好きな著者の評価の高い本
├─ covers           after sources   openBD で書影などを補う
└─ saved            after covers    候補を入れ替える
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `sources` | - | 必須 | なし。子をまとめるだけ | なし。子が全部失敗しても `succeeded` | 自分 | 子による |
| `llm` | - | 任意 | `candidates:整数` | `child-failed` | 自分 | 子による |
| `proposals` | - | 必須 | `proposals:整数` | `llm-failed` (再試行可、`none`) | LLM (`book_suggest`) | 上限 240 秒 |
| `checked` (`key` は束の番号、1 束 5 冊まで) | `proposals` | 必須 | `found:整数` | `source-unavailable` (再試行可、`none`) | Google Books、国会図書館 | 1 冊の上限 60 秒、束で 300 秒 |
| `rakuten` | - | 任意 | `candidates:整数` | `source-unavailable` (再試行可、`none`) | 楽天ブックスの API | 8 回まで、上限 240 秒 |
| `google` | - | 任意 | `candidates:整数` | 同上 | Google Books の API | 5 回まで、上限 150 秒 |
| `covers` | `sources` | 任意 | `filled:整数` | 同上 | openBD | 1 秒、上限 30 秒 |
| `saved` | `covers` | 必須 | `suggestions:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |

- 深さは 4、単位は最大 14。LLM の挙げた本は、設定の数 (30 まで) までを確かめる。
- Google Books と国会図書館をどちらも使わない設定なら、`llm` を足さない。楽天の ID が無ければ、`rakuten` を足さない。
- 失敗があって候補が 0 件なら、前の候補を残す。

成功の `data` は `result`。`suggestions[]` ([薦めの形](#薦めの形))、`generatedAt`、`errors[]`、`byOrigin` (出どころごとの数)。

| 入力・状況 | 期待結果 |
|---|---|
| 本が 1 冊も無く、使える相手も無い | `succeeded` の応答一つ。`suggestions` は空 |
| ふだんの棚 | 1 秒で `pending`。`google` や `rakuten` が先に終わり、`saved` の後に push で終端が届く |
| LLM が失敗 | `llm` は `failed`、根は `succeeded`。売れ筋と高評価だけで入れ替える |

切り替え: `ctx` が無ければ、終わるまで答えない。もう動いていれば `409 サジェスト生成が実行中です`。相手は画面 (`ui/books/screens.cpp`)。
`ctx` が無ければ、LLM の挙げた本を 1 冊ずつ確かめる。どちらも 30 冊までを確かめる。画面が替わるまで今の応答を残す。

## book.suggestion.dismiss

`POST /api/books/suggestions/{id}/dismiss`。単発、副作用あり。候補を隠し、同じ題名をこの先も薦めない。
応答は `{ "ok": true }`、無ければ `404 not found`。同じ要求を重ねてよい。

## book.weekly.run

週に 1 度の巡回 (新刊を探し、薦める本を作り直す) を、今すぐ動かす。

| 項目 | 内容 |
|---|---|
| 目的 | 巡回を手で動かして確かめる |
| 口 | `POST /api/books/run-weekly`。チェーン |
| 使う相手 | リポの中に、呼ぶ側は無い |
| 副作用 | [book.release.check](#bookreleasecheck) と [book.suggestion.refresh](#booksuggestionrefresh) の両方。週に 1 度の巡回を済みにはしない |
| `timeoutMs` | 4510000。新刊の 3610 秒に、薦めの 900 秒を足した |
| `durable` | `true` |
| 同時に進める数 | 1 つ。[book.release.check](#bookreleasecheck) と合わせて数える |

```text
book-weekly
├─ releases                          book.release.check と同じ子を持つ
└─ suggestions     after releases    book.suggestion.refresh と同じ子を持つ
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `releases` | - | 必須 | `found:整数, errors:文字列[]` | `sources-failed` (再試行可、`partial`)。1 件でも失敗があれば | [新刊の表](#新刊のチェーンの形)と同じ | 上限 3610 秒 |
| `suggestions` | `releases` | 必須 | `suggestions:整数, errors:文字列[]` | 同上 | [薦めの表](#薦めのチェーンの形)と同じ | 上限 900 秒 |

深さは 5、単位は最大 26。見つけた新刊は、`suggestions` が失敗しても残る。

成功の `data` は `result`。`newReleases` ([book.release.check](#bookreleasecheck) の `result`) と `suggestionCount`。

| 入力・状況 | 期待結果 |
|---|---|
| 見張りも本も無く、相手がすぐ答える | `succeeded` の応答一つ |
| ふだんの週 | 1 秒で `pending`。`releases`、`suggestions` の順に終わり、push で終端が届く |
| 国会図書館に届かない | `releases` は `failed`、`suggestions` は `skipped`、根は `failed`。見つけた新刊は残る |

切り替え: `ctx` が無ければ、終わるまで答えない。もう動いていれば `409 巡回が実行中です`。相手が一つでも失敗すると `500` になり、理由は記録にだけ残る。
自動の巡回は、口を通らずに同じ仕事を呼び、失敗すると 6 時間後にやり直す。

## book.import.state

`GET /api/books/import/state`。単発、副作用なし。応答は `state`。`lastImportedOn` (日付か `null`)、`lastImportedCount` (足した数と直した数の合計)、
`lastReminderOn` (取り込みを促した日か `null`)。

## book.import.run

`POST /api/books/import`。単発、副作用あり。書き出した読書の記録を棚に足す。

| 項目 | 内容 |
|---|---|
| 大きさ | 本文は 64 MiB まで。読む前に `同じ端末` を確かめる |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `text` | 文字列 | 必須 | 1〜20971520 字。CSV か、Kindle の `My Clippings.txt` の中身 |
| `format` | 文字列 | 任意 | `auto` (既定)、`csv`、`clippings` |

応答は `result`。`parsed` (読めた件)、`inserted` (足した本)、`updated` (読んだ日か ASIN を足した本)、`skipped` (変えなかった本)。

全部が一度に入るか、何も入らない。同じ `isbn13` か同じ題名の本は一つになる。評価と感想は変えない。同じ要求を重ねてよい。

| エラー | 条件 |
|---|---|
| `400 invalid import payload` | 形が違う |

| 入力・状況 | 期待結果 |
|---|---|
| 題名の列が無い CSV | 200。`parsed` は 0 |
| 同じ中身を 2 回 | 2 回目は全部 `skipped` |

## book.config.read

`GET /api/books/config`。単発、副作用なし。応答は [設定の形](#設定の形)。`rakutenApplicationId` は、終わりの 4 字だけを見せる。

## book.config.update

`PUT /api/books/config`。単発、副作用あり。設定の全部を置き換える。要求と応答は [設定の形](#設定の形)。

`rakutenApplicationId` が空か、伏せたままの形なら、今の値を保つ。この口で消すことはできない。
形が違えば `400 invalid books config`。同じ要求を重ねてよい。

### 設定の形

| 項目 | 型 | 必須 | 値域と既定 |
|---|---|---|---|
| `enabled` | 真偽 | 必須 | 週に 1 度の巡回。既定 `true` |
| `weeklyDay`、`weeklyHour` | 整数 | 必須 | 0〜6 (0 は日曜)、0〜23。既定 1、8 |
| `watchMinRating` | 整数 | 必須 | 1〜5。既定 4。この評価からの本を手がかりにする |
| `maxWatchTargets` | 整数 | 必須 | 1〜100。既定 30 |
| `newReleaseLookbackDays`、`newReleaseLookaheadDays` | 整数 | 必須 | 1〜365、0〜365。既定 60、120 |
| `suggestionCount` | 整数 | 必須 | 1〜30。既定 12 |
| `sources` | オブジェクト | 必須 | `googleBooks`、`openbd`、`ndl`、`rakuten` の真偽。既定は全部 `true` |
| `rakutenApplicationId` | 文字列 | 任意 | 120 字まで。空なら楽天を使わない |
| `defaultsVersion` | 整数 | 任意 | 0 か 1。応答では 1 |

## C++ の版に無い口

無い。TS の版の口は、全部ある。
