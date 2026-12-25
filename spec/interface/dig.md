# dig — 調査とワードクラウドの API

調査 (ディグ) は、問い一つから Web の検索と LLM の要約を作る。ワードクラウドは、ブックマークや調査の結果から重みの付いた語を取り出す。
仕組みは [feature/dig.md](../feature/dig.md) と [feature/wordcloud.md](../feature/wordcloud.md)、表は [data/dig.md](../data/dig.md) と
[data/wordcloud.md](../data/wordcloud.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`既知の端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

### 状態

調査とワードクラウドは、同じ 3 つの `status` を使う。

| `status` | 意味 | 埋まる項目 |
|---|---|---|
| `pending` | 受け付けた。待っているか、作っている | 調査では、届いた分の `raw_results` と `preview` |
| `done` | できた | `result` |
| `error` | 失敗した | `error` (500 字まで)。`result` は `null`。調査の `raw_results` と `preview` は残る |

調査の `status` は、詳しい調査だけで決まる。検索と下見は、失敗しても `status` に出ず、項目が `null` のままになる。
`done` になった後に、遅れて下見が届くこともある。

| 現在状態 | 操作・事前条件 | 処理と副作用 | 遷移先 | 応答・エラー | 再実行・復旧 |
|---|---|---|---|---|---|
| 無し | [調べる](#digsessionstart)、[雲を作る](#wordcloudcreate) | 行を作り、列に積む | `pending` → `done` か `error` | 番号 | 重ねると、別の行ができる |
| `pending` | 本体が再起動 | 列が消える。起動のときに、途中で止まったことを `error` に書く | `error` | - | 調査は、もう一度頼む。雲は、新しく作る |
| `error`、`done` | もう一度作る口は無い | - | - | - | 新しく頼む |
| 調査のどれでも | [消す](#digsessiondelete) | 行を消す。動いている仕事は止まらず、結果は捨てる | 無し | `ok: true` | 二度目は 404 |

## dig.session.start

問い一つを調べ始める。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、問いの検索結果、下見、詳しい調査を、出来た順に見せる |
| 口 | `POST /api/dig`。[チェーン](chain.md) |
| 副作用 | 調査の行を作り、結果を書く。検索エンジンと LLM を呼ぶ。詳しい調査が終わると端末へ通知を送る |
| `timeoutMs` | 2500000。詳しい調査の 600 秒に、前の 3 つを待つ 1800 秒と、保存の分を足した |
| `durable` | `true`。再起動するとチェーンは `interrupted` で終わり、行は `error` になる。検索の相手を残していないので、作り直さない |
| `cancel` | 検索と LLM を打ち切り、行を `error` (「調査を取り消しました」) にする。詳しい調査の順番を待っている間なら、すぐ終わる |
| 同時に進める数 | 詳しい調査は全体で 1 つずつ動かし、待ちは 3 つまで。超えたら `CHAIN_BUSY` |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `query` | 文字列 | 必須 | 空は不可。空白だけは通る。長さの上限は無い |
| `search_engine` | 文字列 | 任意 | [dig.engine.list](#digenginelist) の `key`。既定 `default`。知らない値は断らず、`default` と同じに扱う |
| `theme` | 文字列 | 任意 | 60 字まで。長ければ切る。空なら問いの初めの一文から 30 字までで作り、作れなければ `null` |
| `origin` | オブジェクト | 任意 | `kind: "review"`、`repo`、`date` (`YYYY-MM-DD`)、`file`。一つでも違えば、無いものとして扱う |

### チェーンの形

```text
dig-session
├─ session                           作った行の番号を知らせる
├─ search-page                       検索結果のページを読む (LLM なし)  ┐
├─ preview                           下見を書く (LLM)                   │ 並列
└─ research                          詳しく調べ、要約と出典を書く (LLM) ┘
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `session` | - | 必須 | `id:整数, theme:文字列か null` | `storage-failed` (再試行可、`none`) | 自分 | すぐ |
| `search-page` | - | 任意 | `engine:文字列, results:{title, url, snippet, domain}[]` (10 件まで) | `search-unavailable` (再試行可、`none`) | DuckDuckGo か Bing の検索のページ | 数秒、上限 12 秒 |
| `preview` | - | 任意 | `aiOverview:文字列, results:{title, url, snippet, domain}[]` | `llm-failed` (再試行可、`none`) | LLM (`dig_preview`) | 上限 90 秒 |
| `research` | - | 必須 | `summary:文字列, sources:{url, title, snippet, topics}[]` | `llm-failed` (再試行可、`none`) | LLM (`dig`) | 上限 600 秒 |

- 深さは 2、単位は 5。目安の時間はコードにある上限で、計った値ではない。
- `research` は、始める前に、同じテーマで済んだ新しい 8 回分の問い、語、出典を DB から読み、依頼の文に入れる。
- `search-page` は、`search_engine` が `bing` なら Bing から、ほかは DuckDuckGo から試し、取れなければもう片方を試す。
- `research` だけが列の順番を待つ。待つ間は `accepted` のままで、`search-page` と `preview` は待たずに始まる。
- 三つは互いの結果を使わない。失敗しても、ほかの二つは止めない。
- `search-page` と `preview` の結果は確定前の案である。画面は `research` が終わるまでの間だけ見せる。
- 三つの結果は、終わった時点でそれぞれ行に保存する。`research` が失敗しても、先の二つは残る。

### 応答とエラー

成功の `data` は `id`、`query`、`theme`、`summary`、`sources`。`pending` の間は入れない。`id` は、はじめに終わる `session` の結果で分かる。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `query` が無い、空 | 要求を直す |
| `CHAIN_BUSY` | 1 | 待ちが 3 つを超えた | 時間を置いて、同じ要求を出し直す |

根の失敗は `child-failed`。行の `status` は `error` になり、理由は `error` に残る。

| 入力・状況 | 期待結果 |
|---|---|
| 三つとも 1 秒以内に答える | `succeeded` の応答一つ |
| ふだんの問い | 1 秒で `pending`。`search-page`、`preview`、`research` の順に push が届く |
| 検索のページが読めない | `search-page` は `failed`、根は `succeeded` |
| `research` の LLM が失敗 | 根は `failed`。`preview` の結果は残る |
| 途中で本体が再起動 | `failed` (`interrupted`)。行は `error` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 同じ path。`id`、`queued: true`、`theme`、`search_engine`、`origin` をすぐ返す。空の `query` は `400 query required` |
| 今の相手 | 画面 (`ui/dig/screens.cpp`)。結果は 2 秒ごと、一覧は 4 秒ごとに読み直し、`raw_results` と `preview` と `result` を見る |
| 変わったこと | どちらの頼み方でも、下見が前の調査を待たずに始まる。チェーンでは、検索と下見の失敗も届く |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## dig.session.list

`GET /api/dig`。単発、副作用なし。調査を新しい順に 30 件まで返す。頁は無い。

要求の query は `theme` (任意、完全一致)。応答は `items[]` で、一件は `id`、`query`、`theme`、`status`、`created_at`。

## dig.session.read

`GET /api/dig/{id}`。単発、副作用なし。無ければ `404 not found`。

| 応答 | 型 | 内容 |
|---|---|---|
| `id`、`query`、`theme`、`status`、`error`、`created_at` | - | [状態](#状態)。`theme` は無ければ `null` |
| `raw_results` | オブジェクトか `null` | 検索結果のページ。`engine`、`results[]`、`fetched_at` |
| `preview` | オブジェクトか `null` | 下見。`ai_overview`、`results[]` |
| `result` | オブジェクトか `null` | 詳しい調査。`query`、`summary`、`sources[]` (`url`、`title`、`snippet`、`topics[]` は 6 個まで) |
| `origin_kind`、`origin_repo`、`origin_date`、`origin_file` | 文字列か `null` | レビューから始めたときの出どころ |

`result_json`、`preview_json`、`raw_results_json` (同じ中身の文字列) と、共有のための `owner_user_id`、`owner_user_name`、`shared_at`、`shared_origin` も入る。

## dig.session.delete

`DELETE /api/dig/{id}`。単発、副作用あり。調査を消す。作ったワードクラウドと、辞書のつながりは残る。応答は `ok: true` と `id`。

| エラー | 条件 |
|---|---|
| `400 invalid id` | 番号に読めない |
| `404 not found` | 無い |

## dig.review.list

`GET /api/dig/by-review`。単発、副作用なし。レビューの一つのファイルから始めた調査を、新しい順に返す。C++ の版から呼ぶ所は無い。

要求の query は `repo`、`date` (`YYYY-MM-DD`)、`file` で、全部必須。応答は `items[]`。一件は `id`、`query`、`theme`、`status`、`error`、
`created_at`、`origin_*` と、文字列のままの `result_json`、`preview_json`、`raw_results_json`。

| エラー | 条件 |
|---|---|
| `400 repo / date / file required` | どれかが無い |
| `400 date YYYY-MM-DD` | `date` の形が違う |

## dig.engine.list

`GET /api/dig/engines`。単発、副作用なし。選べる検索エンジンを返す。応答は `items[]` (`key`、`name`、`label`)。
`key` は `default`、`google`、`bing`、`duckduckgo`、`brave`。

## dig.theme.list

`GET /api/dig/themes`。単発、副作用なし。テーマを、最後に調べた順に 60 件まで返す。応答は `items[]` (`theme`、`session_count`、`last_at`、`last_query`)。

## dig.sources.save

`POST /api/dig/{id}/save`。調査の出典などの URL を、まとめてブックマークにする。

木、単位、上限、要求の `urls`、応答は [visit.bookmark](visit.md#visitbookmark) と同じ[チェーン](chain.md)で、根の名前だけが `dig-page-save` になる。同時に進める数も合わせて数える。
path の `id` は使わない。無い調査の番号でも、`urls` をそのまま保存する。`urls` が配列でなければ `400 urls[] required`。

切り替え: `ctx` が無ければ、全部のページを順に取り終わるまで答えない。相手は画面 (`ui/dig/screens.cpp`) だけ。

## wordcloud.create

ブックマークか調査の結果から、ワードクラウドを作る。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、集めた記事の要点の語を見せる |
| 口 | `POST /api/wordcloud`。[チェーン](chain.md) |
| 副作用 | 雲の行を作り、結果を書く。LLM を呼ぶ |
| `timeoutMs` | 1250000。LLM の 300 秒に、前の 3 つを待つ 900 秒と、読み書きの分を足した |
| `durable` | `true`。再起動すると行は `error` になる。材料の文を残していないので、作り直さない |
| `cancel` | LLM を打ち切り、行を `error` (「作成を取り消しました」) にする |
| 同時に進める数 | [wordcloud.bookmark.create](#wordcloudbookmarkcreate) と合わせて 1 つずつ動かし、待ちは 3 つまで。超えたら `CHAIN_BUSY` |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `origin` | 文字列 | 必須 | `bookmarks` か `dig` |
| `category` | 文字列 | 任意 | `bookmarks` のとき。空なら全部のブックマーク |
| `digId` | 数 | `dig` のとき必須 | `done` の調査の番号 |
| `parentCloudId` | 数 | 任意 | 掘った元の雲。あるかは確かめない |
| `parentWord` | 文字列 | 任意 | 元の雲のどの語から掘ったか |

```text
word-cloud                     受け付けて、行を作る
├─ documents                   材料の文を集める
└─ words      after documents  語と重みを取り出す (LLM)
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `documents` | - | 必須 | `id:整数, documents:整数` | `storage-failed` (再試行可、`none`) | 自分 | すぐ |
| `words` | `documents` | 必須 | `words:整数, kept:整数` | `llm-failed` (再試行可、`none`) | LLM (`cloud_extract`) | 上限 300 秒 |

- 深さは 2、単位は 3。`words` は列の順番を待ち、待つ間は `accepted` のまま。材料は、ブックマークなら新しい 80 件まで (要約は 800 字まで)、調査なら出典 30 件まで。
- 成功の `data` は `id`、`label`、`summary`、`words`。`pending` の間は入れない。`id` は `documents` の結果で先に分かる。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `origin` が違う | 要求を直す |
| `MEMORIA_NOT_FOUND` | 0 | 調査が無い | 番号を直す |
| `MEMORIA_CONFLICT` | 0 | 調査が `done` でない、出典もブックマークも無い | 材料ができてから頼む |
| `CHAIN_BUSY` | 1 | 待ちが 3 つを超えた | 時間を置いて、同じ要求を出し直す |

根の失敗は `child-failed`。行の `status` は `error` になる。

| 入力・状況 | 期待結果 |
|---|---|
| LLM が 1 秒以内に答える | `succeeded` の応答一つ |
| ふだんの調査 | 1 秒で `pending`。`words` が終わると push で終端が届く |
| LLM の答えが読めない | `words` は `failed`、根は `failed`。`error` に答えの初めの 400 字が残る |

| 切り替え | 内容 |
|---|---|
| 今の口 | 同じ path。`id` と `queued: true` をすぐ返す。断るときは `400 body required`、`400 origin must be bookmarks or dig`、`400 no bookmarks`、`404 dig session not found`、`400 dig status: <状態>`、`400 dig has no sources` |
| 今の相手 | 画面 (`ui/dig/screens.cpp`)。読み直して `status` を見る |
| 変わったこと | チェーンでは、終わりと失敗が届く。取り消せる |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## wordcloud.bookmark.create

`POST /api/bookmarks/{id}/wordcloud`。ブックマーク 1 件の、保存した本文 (12,000 字まで) から雲を作る。

木、単位、期限、応答は [wordcloud.create](#wordcloudcreate) と同じ[チェーン](chain.md)で、根の名前だけが `bookmark-word-cloud` になる。要求は path の `id` だけで、本文は読まない。
ブックマークが無ければ `404 not found`。保存したページが無くても、題名と要約だけで作る。切り替えも同じで、相手は画面 (`ui/bookmarks/screens.cpp`) だけ。

## wordcloud.bookmark.read

`GET /api/bookmarks/{id}/wordcloud`。単発、副作用なし。そのブックマークの、できあがった最も新しい雲を返す。C++ の版から呼ぶ所は無い。

応答は `cloud` で、中身は [wordcloud.read](#wordcloudread) から `related_pages` を除いたもの。`done` の雲が無ければ `cloud` は `null`。
ブックマークが無ければ `404 not found`。

## wordcloud.list

`GET /api/wordcloud`。単発、副作用なし。雲を新しい順に 30 件まで返す。C++ の版から呼ぶ所は無い。

応答は `items[]`。一件は `id`、`origin`、`origin_dig_id`、`origin_bookmark_id`、`parent_cloud_id`、`parent_word`、`label`、`status`、`created_at`。

## wordcloud.read

`GET /api/wordcloud/{id}`。単発、副作用なし。無ければ `404 not found`。

| 応答 | 型 | 内容 |
|---|---|---|
| `id`、`label`、`status`、`error`、`created_at` | - | [状態](#状態) |
| `origin` | 文字列 | `bookmarks`、`bookmark`、`dig`、`merged` |
| `origin_dig_id`、`origin_bookmark_id`、`parent_cloud_id`、`parent_word` | 数、文字列、`null` | 材料と、掘った元 |
| `result` | オブジェクトか `null` | `summary` と `words[]` (`word`、`weight` は 1〜100、`sources`、`kept`、`reason`)。まとめた雲は `merged_from[]` と `base_summary` も |
| `result_json` | 文字列か `null` | `result` と同じ中身の文字列 |
| `related_pages[]` | 配列 | 材料のページ。`url`、`title`、`snippet` (200 字まで)、`kind` (`bookmark` か `dig-source`) |

`origin` が `bookmarks` の `related_pages` は、作ったときの材料でなく、今の新しいブックマーク 16 件になる。`merged` は、元の雲のページを 30 件まで集める。

## wordcloud.graph

`GET /api/wordcloud/{id}/graph`。単発、副作用なし。掘った元と先の雲を、近い順にたどって返す。無ければ `404 not found`。

要求の query は `radius` (任意、1〜3、既定 3)。範囲の外の値は、近い方の端に直す。0 は既定になる。

| 応答 | 型 | 内容 |
|---|---|---|
| `current`、`radius` | 数 | 中心の番号と、使った半径 |
| `nodes[]` | 配列 | `id`、`label`、`parent_cloud_id`、`parent_word`、`origin`、`depth`、`total_weight`、`top_words[]` (5 語まで)、`summary` (200 字まで)、`truncated_children` (半径の外にある、この先の雲の数) |
| `edges[]` | 配列 | `from`、`to`、`label` |

先の雲は `done` のものだけをたどる。節の数の上限は無い。

## wordcloud.siblings

`GET /api/wordcloud/{id}/siblings`。単発、副作用なし。同じ雲から掘った、できあがったほかの雲を新しい順に返す。

応答は `items[]` (`id`、`label`、`status`、`parent_word`、`created_at`)。元の雲が無ければ空になる。雲が無ければ `404 not found`。

## wordcloud.merge

`POST /api/wordcloud/merge`。単発、副作用あり。できあがった雲を一つにまとめた、新しい雲を作る。LLM は使わない。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `cloudIds` | 数の配列 | 必須 | 2 個以上。同じ番号を重ねてもよく、重ねた分だけ重みが増える |
| `label` | 文字列 | 任意 | 200 字まで。空なら元の名前をつないで作る |

応答は `{ "id": n }`。できた雲は、すぐ `done` になる。語は 80 個まで。`done` でない雲は飛ばす。重ねて頼むと、別の雲ができる。

| エラー | 条件 |
|---|---|
| `400 cloudIds[] (>=2) required` | 番号が 2 個に足りない |
| `400 need at least 2 completed clouds` | `done` の雲が 2 個に足りない |

## wordcloud.word.check

`POST /api/wordcloud/validate-word`。副作用なし。語が、雲の内容と関係があるかを LLM に聞く。画面は、雲に無い語で掘る前に呼ぶ。

| 項目 | 内容 |
|---|---|
| 答え方 | [チェーン](chain.md)。LLM の答えを最長 60 秒待つ |
| `timeoutMs` | 65000 |
| `durable` | `false` |
| 同時に進める数 | 2 つまで。待ちは持たない。超えたら `CHAIN_BUSY` |

要求は `word` と `context` で、どちらも文字列、必須。

```text
word-check
└─ judge       関係があるかを答える (LLM)
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `judge` | - | 必須 | `related:真偽, reason:文字列` | `llm-failed`、`reply-unreadable` (どちらも再試行可、`none`) | LLM (`cloud_validate`) | 上限 60 秒 |

深さは 2、単位は 2。成功の `data` は `related` と `reason`。根の失敗は `child-failed`。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `word` か `context` が文字列でない | 要求を直す |
| `CHAIN_BUSY` | 1 | 2 つ動いている | 時間を置いて、同じ要求を出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| LLM が 1 秒以内に答える | `succeeded` の応答一つ |
| ふだんの LLM | 1 秒で `pending`、終わると push で終端が届く |
| LLM を起こせない | `judge` は `failed`、根は `failed` |

切り替え: `ctx` が無ければ、答えが出るまで返さない。LLM の失敗は `500` と `error`、文字列でない項目は `400 word and context required`、本体が止まるところは `503 stopping`。
読めない答えは失敗にせず、200 で `related: false` と `reason: "parse error"` を返す。相手は画面 (`ui/dig/screens.cpp`) だけ。
