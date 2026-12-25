# ai-hub — AI 記事、記事ネタ、助言の API

前の日の作業から技術記事と記事のネタを作り、1 週間の記録から助言を書く。仕組みは [feature/ai-hub.md](../feature/ai-hub.md) にある。
記事を渡す先の Tabula は [feature/local-tabula.md](../feature/local-tabula.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

- `{id}` が数でなければ `400 invalid id`、行が無ければ `404 not found`。下の「エラー」には繰り返さない。
- `created_at` は UTC の `YYYY-MM-DDTHH:MM:SS.sssZ`。
- 記事と助言は、毎朝、設定した時刻 (既定は 6 時) にも、口を通らずに作る。

### 記事ネタの状態

| 現在状態 | 操作・事前条件 | 処理と副作用 | 遷移先 | 応答・エラー | 再実行・復旧 |
|---|---|---|---|---|---|
| `pending` | [記事にする](#aiseedwrite) | LLM に書かせ、記事を 1 本足す。書いている間も状態は変わらない | `done` | 記事 | 失敗なら `pending` のままで、もう一度頼める |
| `pending` | [やめる](#aiseeddismiss) | 状態だけを書く | `dismissed` | `ok: true` | 可。同じ値になる |
| `done`、`dismissed` | 記事にする | 同じように書かせる。記事がもう 1 本増える | `done` | 記事 | 重ねると増える |
| `done` | やめる | 状態だけを書く。記事は残る | `dismissed` | `ok: true` | 可 |

## ai.article.import

`PUT /api/ai/articles/imports/{key}`。単発、副作用あり。Concordia が、公開を認めたナレッジの記事を AI 記事に入れる。

| 項目 | 内容 |
|---|---|
| 認証と認可 | loopback に直接来た同じ出所の要求だけ。中継を通ったものは `403 local_only` |
| 使う相手 | `concordia`。10 秒待ち、届かなければ 60 秒より後に同じ鍵で送り直す |
| 本文の上限 | 16 MiB |
| 版 | 同じ鍵の記事は一つ。送り直してよい |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `key` (path) | 文字列 | 必須 | 小文字の UUID 版 4 |
| `title`、`body_md` | 文字列 | 必須 | 空白だけは不可 |
| `source_url` | 文字列 | 必須 | `http` か `https` の URL |

応答は `id` (整数)。初めて入れたときは 201、前に入れてあれば 200 で同じ番号を返す。2 回目の中身が違っても、前の記事のまま変えない。

| エラー | 条件 |
|---|---|
| `403 local_only` | loopback に直接来ていない |
| `400 invalid_publication_key` | `key` の形が違う |
| `400 invalid_article` | 必須の項目が無い、`source_url` の形が違う |

| 入力・状況 | 期待結果 |
|---|---|
| 応答が届かず、同じ要求を送り直す | 200 と同じ `id`。記事は増えない |
| 入れた記事を日付の範囲で探す | 出ない。`for_date` が `null` のため |

## ai.article.list

`GET /api/ai/articles`。単発、副作用なし。記事を、対象の日 (無ければ作った日) の新しい順に返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit` | 整数 | 任意 | 既定 50、1 から 500 |
| `from`、`to` | 文字列 | 任意 | `YYYY-MM-DD`。`for_date` の範囲。形が違えば無視する |
| `tag` | 文字列 | 任意 | `分類:値`。何度も書け、全部に合う記事だけになる。`:` の無いものは無視する |

応答は `articles[]`。一件は [記事の形](#記事の形)。`tag` を渡すと、新しい 500 件の中から探す。全部の件数は [ai.tag.list](#aitaglist) の `total` で読む。

| 入力・状況 | 期待結果 |
|---|---|
| `tag=言語:C%2B%2B&tag=技術領域:DB` | 2 つとも付いた記事 |

## ai.article.read

`GET /api/ai/articles/{id}`。単発、副作用なし。応答は `article` ([記事の形](#記事の形))。
リポの中と、手元にあるほかのサービスの写しには、呼ぶ所が無い。画面は一覧の応答を使う。

## ai.article.export

`GET /api/ai/articles/{id}/export.md`。単発、副作用なし。記事を Markdown のファイルとして渡す。

応答は `text/markdown; charset=utf-8`。頭に題名、日付、出所の種類、タグを書いた部分があり、続けて本文と出所が入る。
`content-disposition` に、英数字だけの名前 (`ai-article-<id>.md`) と、題名から作った名前の両方を付ける。

## ai.article.repair

`POST /api/ai/articles/repair-bodies`。単発、副作用あり。昔の版が JSON のまま入れた本文を、Markdown に直す。LLM は呼ばない。
リポの中と、手元にあるほかのサービスの写しには、呼ぶ所が無い。

新しい 500 件を見る。応答は `repaired` (直した数) と `considered` (見た数)。直した記事はもう当たらないので、重ねてよい。

## ai.article.retag

記事のタグを、LLM に付け直させる。

| 項目 | 内容 |
|---|---|
| 目的 | タグの付かなかった記事を、まとめて直す |
| 口 | `POST /api/ai/articles/retag`。[チェーン](chain.md)。1 回に 100 件まで |
| 使う相手 | リポの中と、手元にあるほかのサービスの写しには、呼ぶ所が無い |
| 副作用 | 記事の `tags` を替える。`プロジェクト` のタグは残す。LLM を呼ぶ |
| `timeoutMs` | 1850000。1 件 180 秒の LLM を 10 件続ける束に、保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 全体で 1 つ。動いている間の別の要求は `CHAIN_BUSY` |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `id` | 数 | 任意 | 直す記事。省くか数でなければ、`プロジェクト` のほかのタグが無い記事の全部 |

```text
article-retag
├─ select                            直す記事を選ぶ
└─ tagging      after select
   └─ batch × 10 件ごとの束の数 (上限 10)   並列
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `select` | - | 必須 | `considered:整数, remaining:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |
| `tagging` | `select` | 必須 | なし。子をまとめるだけ | `child-failed` | 自分 | 子による |
| `batch` (`key` は束の番号) | - | 任意 | `updated:整数, failed:整数`。`failed` には、LLM がタグを選ばなかった記事も入る | `llm-failed` (再試行可、`none`)。束の全部で LLM が失敗したとき | LLM (`article_tags`) | 上限 1800 秒 |

深さは 3、単位は最大 13。成功の `data` は `updated`、`considered`、`remaining` (次の回に残した数)。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `CHAIN_BUSY` | 1 | 動いている | 終わってから、同じ要求を出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| 直す記事が無い | `succeeded` の応答一つ。`considered` は 0 |
| 25 件ある | 1 秒で `pending`。3 つの束が、終わった順に届く |
| 1 つの束の LLM が全部失敗 | その束は `failed`、根は `succeeded`。その記事のタグは前のまま |

| 切り替え | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、最大 500 件を 1 件ずつ順に直し、全部終わるまで答えない。`{ updated, considered }` を 200 で返す。無い `id` は、どちらも 0 になる |
| 今の相手 | 無い |
| 変わったこと | チェーンでは、途中の数と、LLM に届かないことが分かる。1 回が 100 件までになり、残りの数が返る |
| 並べて動かす間 | 呼ぶ所が無いので、並べない |

## ai.article.transcribe

記事を Tabula の文書に写す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、気に入った記事をノートへ移す |
| 口 | `POST /api/ai/articles/{id}/transcribe`。[チェーン](chain.md)。Tabula の返事を待つ |
| 認証と認可 | [`手元の Tabula`](common.md#来てよい相手) |
| 副作用 | Tabula に文書ができ、記事の `note_id` に番号が入る |
| `timeoutMs` | 26000。Tabula の 20 秒に、保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 同じ記事は 1 つで、二つ目は[相乗り](common.md#相乗り)する。全体では 4 つまで。超えたら `CHAIN_BUSY` |

要求は path の `id` だけ。本文は読まない。

```text
article-transcribe
├─ import                            Tabula に渡す
└─ remember     after import         番号を記事に書く
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `import` | - | 必須 | `noteId:文字列` | `tabula-unavailable` (再試行可、`unknown`) | Tabula の取り込みの口 | 1 秒、上限 20 秒 |
| `remember` | `import` | 必須 | なし。番号は `import` の結果と同じ | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |

深さは 2、単位は 3。成功の `data` は `note` (`id` だけを持つ) と `url` (開く番地)。Tabula の返事のほかの項目は入れない。

中身が同じなら、Tabula に渡す鍵も同じになる。根の失敗は `child-failed`。

| 入力・状況 | 期待結果 |
|---|---|
| Tabula が 1 秒以内に答える | `succeeded` の応答一つ |
| Tabula が遅い | 1 秒で `pending`。`remember` が終わると push で終端が届く |
| Tabula に届かない | 根は `failed`。`note_id` は変わらない |

| 切り替え | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、終わるまで答えない。成功は 201 と Tabula の返事、Tabula の失敗は 502 と `error` (理由) |
| 今の相手 | 画面 (`ui/ai/article_screens.cpp`) |
| 変わったこと | チェーンでは、届かなかったことと、文書ができたかもしれないこと (`unknown`) が分かる |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

### 記事の形

| 項目 | 型 | 内容 |
|---|---|---|
| `id`、`title`、`body_md` | 整数、文字列、文字列 | 本文は Markdown |
| `topic_key` | 文字列か `null` | LLM が付けた題材の印。ナレッジの記事では `concordia:knowledge:<key>`。同じ題材を見分けるのに使うのは、ナレッジの記事だけ |
| `source_refs[]` | 配列 | 出所。`kind`、`ref`、`repo` (無ければ `null`)。ナレッジの記事には `repo` が無い |
| `origin` | 文字列 | `digest` (1 日のまとめから) か `requested` (頼まれたものと、ナレッジ) |
| `for_date` | 文字列か `null` | 元の作業の日 |
| `tags[]` | 配列 | `category` (`言語`、`プロジェクト`、`内容タイプ`、`技術領域`、`その他`) と `value` |
| `note_id` | 文字列か `null` | 写した先の Tabula の文書 |
| `created_at` | 文字列 | - |

## ai.tag.list

`GET /api/ai/tags`。単発、副作用なし。記事に付いたタグを、多い順に全部返す。

応答は `tags[]` (`category`、`value`、`count`) と、記事の全部の数の `total`。

## ai.seed.list

`GET /api/ai/seeds`。単発、副作用なし。記事のネタを、新しい順に 100 件まで返す。

`status` (query) は `pending`、`done`、`dismissed`。省くと `pending`、空にすると全部、知らない値なら 0 件になる。

応答は `seeds[]`。一件は `id`、`title`、`summary`、`angle`、`source_refs[]`、`for_date`、`status`、`article_id` (記事にしていなければ `null`)、`created_at`。

## ai.seed.write

ネタを、LLM に記事にさせる。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、選んだネタを記事にさせる |
| 口 | `POST /api/ai/seeds/{id}/request`。[チェーン](chain.md) |
| 副作用 | 記事を 1 本足し、ネタを `done` にする。LLM を呼ぶ |
| `timeoutMs` | 370000。記事とタグの LLM の 180 秒ずつに、保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 同じネタは 1 つで、二つ目は[相乗り](common.md#相乗り)する。全体では 2 つまで。超えたら `CHAIN_BUSY` |

要求は path の `id` だけ。本文は読まない。

```text
seed-article
├─ write                             記事を書く (LLM)
├─ tags         after write          タグを付ける (LLM)
└─ save         after tags           記事とネタを保存する
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `write` | - | 必須 | `title:文字列, chars:整数` | `llm-failed` (再試行可、`none`)。返事が空のときも | LLM (`article_write`) | 上限 180 秒 |
| `tags` | `write` | 任意 | `count:整数` | `llm-failed` (再試行可、`none`) | LLM (`article_tags`) | 上限 180 秒 |
| `save` | `tags` | 必須 | `articleId:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |

深さは 2、単位は 4。成功の `data` は `article` ([記事の形](#記事の形))。根の失敗は `child-failed` で、ネタは `pending` のまま残る。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `id` が数でない | 要求を直す |
| `MEMORIA_NOT_FOUND` | 0 | ネタが無い | 一覧を読み直す |
| `CHAIN_BUSY` | 1 | 2 つ動いている | 時間を置いて、同じ要求を出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| LLM が 1 秒以内に答える | `succeeded` の応答一つ |
| ふだんのとき | 1 秒で `pending`。`write`、`tags`、`save` の順に push が届く |
| タグの LLM だけが失敗 | 根は `succeeded`。タグは出所のリポの名前だけになる |
| 記事の LLM が失敗 | `tags` と `save` は `skipped`、根は `failed`。記事は増えない |

| 切り替え | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、書き終わるまで答えない。成功は 201 と `article`、LLM の失敗は 500 と `error` (理由) |
| 今の相手 | 画面 (`ui/ai/seed_screens.cpp`) |
| 変わったこと | チェーンでは、二重に頼んでも一つになる。記事とネタは、どちらも一度に保存する |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## ai.seed.dismiss

`POST /api/ai/seeds/{id}/dismiss`。単発、副作用あり。ネタを使わないことにする。応答は `{ "ok": true }`。重ねてよい。

## ai.digest.candidates

`GET /api/ai/digest/candidates`。単発、副作用なし。日記のある日と、その日の記事の数を、新しい順に返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `from`、`to` | 文字列 | 必須 | `YYYY-MM-DD`。どちらかが無いか形が違えば `400 from/to (YYYY-MM-DD) required` |

応答は `days[]`。一件は `date` と `articleCount`。

## ai.digest.generate

1 日の作業から題材を選び、記事とネタを作る。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、選んだ日の作業から記事を作らせる |
| 口 | `POST /api/ai/digest/run-now`。[チェーン](chain.md) |
| 副作用 | 記事を最大 10 本、ネタを足す。LLM を呼ぶ。前に作った記事とネタは残るので、同じ日に重ねると増える |
| `timeoutMs` | 560000。題材を選ぶ 180 秒と、記事とタグの 180 秒ずつに、材料と保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 同じ日は 1 つで、二つ目は[相乗り](common.md#相乗り)する。全体で 1 つ。動いている間の別の日の要求は `CHAIN_BUSY`。毎朝の分も同じ 1 つに数える |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `date` | 文字列 | 任意 | `YYYY-MM-DD`。省くと昨日 |

```text
ai-digest
├─ material                          その日の出来事と作業の記録を集める
├─ topics       after material       題材を選ぶ (LLM)
├─ articles     after topics         重要なものから記事にする
│  └─ article × 記事の数 (上限 10)   並列
│     ├─ write                       記事を書く (LLM)
│     └─ tags   after write          タグを付ける (LLM)
└─ seeds        after articles       残りと、書けなかったものをネタにする
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `material` | - | 必須 | `events:整数, hasSessionLog:真偽` | `storage-failed` (再試行可、`none`) | 自分 (DB とファイル) | 1 秒、上限 5 秒 |
| `topics` | `material` | 必須 | `count:整数` | `llm-failed` (再試行可、`none`)。返事を読めないときも | LLM (`article_topics`) | 上限 180 秒 |
| `articles` | `topics` | 必須 | `written:整数` | なし。子が全部失敗しても続ける | 自分 | 子による |
| `article` (`key` は題材の番号) | - | 任意 | `articleId:整数` | `child-failed` | 自分 | 子による |
| `write` | - | 必須 | `title:文字列, chars:整数` | `llm-failed` (再試行可、`none`) | LLM (`article_write`) | 上限 180 秒 |
| `tags` | `write` | 任意 | `count:整数` | `llm-failed` (再試行可、`none`) | LLM (`article_tags`) | 上限 180 秒 |
| `seeds` | `articles` | 必須 | `count:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |

- 深さは 4、単位は最大 35。記事の数は設定 `ai_digest.max_articles` で決め、既定は 3、最大 10。
- `article` の結果は、終わった時点で記事として保存されている。続きが失敗しても残る。

成功の `data` は `articles[]` ([記事の形](#記事の形)。`body_md` は除く。長い記事が 10 本あると、結果の上限を超えるため) と `seeds[]` ([ai.seed.list](#aiseedlist) の一件)。根の失敗は `child-failed`。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `date` の形が違う | 要求を直す |
| `CHAIN_BUSY` | 1 | 別の日の分が動いている | 終わってから、同じ要求を出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| 題材が無い日で、LLM が 1 秒以内に答える | `succeeded` の応答一つ。`articles` と `seeds` は空 |
| ふだんの日 | 1 秒で `pending`。記事は書けた順に push で届く |
| 1 本の `write` が失敗 | その `article` は `failed`、題材はネタに入り、根は `succeeded` |
| `topics` の LLM が失敗 | `articles` と `seeds` は `skipped`、根は `failed` |

| 切り替え | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、全部書き終わるまで答えない。記事は 1 本ずつ順に書く。成功は 200 と `articles` (`body_md` もある)、`seeds`、失敗は 500 と `error` (理由)。`date` の形は確かめない |
| 今の相手 | 画面 (`ui/diary/screens.cpp`)。毎朝の分は、口を通らず、記事を 1 本ずつ順に書く |
| 変わったこと | チェーンでは、書けた記事から見え、並列になる |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## ai.advice.read

`GET /api/ai/advice/latest`。単発、副作用なし。いちばん新しく作った助言を返す。対象の日ではなく、作った時刻で決める。

応答は `advice`。まだ無ければ `null`。

| 項目 | 型 | 内容 |
|---|---|---|
| `id`、`for_date`、`created_at` | 整数、文字列、文字列 | - |
| `body_md` | 文字列 | 助言の文 (Markdown) |
| `data_summary` | オブジェクトか `null` | 使った材料の数。`diaries`、`commits`、`tasks` と、有無を 0 か 1 で示す `has_recommendation`、`has_rss_digest` |

## ai.advice.generate

直近 7 日の記録から、助言を書かせる。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、助言を今すぐ書き直させる |
| 口 | `POST /api/ai/advice/run-now`。[チェーン](chain.md) |
| 副作用 | 助言を 1 つ足す。前のものは残る。Actio と LLM を呼ぶ |
| `timeoutMs` | 220000。Actio の 15 秒を 2 回と LLM 180 秒に、材料と保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 全体で 1 つ。二つ目は[相乗り](common.md#相乗り)する。毎朝の分も同じ 1 つに数える |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `date` | 文字列 | 任意 | `YYYY-MM-DD`。この日までの 7 日。省くと今日 |

```text
ai-advice
├─ materials                         材料を集める
│  ├─ records                        日記、commit、おすすめ、ニュース  ┐ 並列
│  └─ tasks                          終わっていないタスク              ┘
├─ write        after materials      助言を書く (LLM)
└─ save         after write          保存する
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `materials` | - | 必須 | なし。子をまとめるだけ | `child-failed` | 自分 | 子による |
| `records` | - | 必須 | `diaries:整数, commits:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |
| `tasks` | - | 任意 | `count:整数` | `actio-unavailable` (再試行可、`none`) | `actio` の `GET /api/tasks` を 2 回 | 1 秒、上限 30 秒 |
| `write` | `materials` | 必須 | `chars:整数` | `llm-failed` (再試行可、`none`)。返事が空のときも | LLM (`ai_advice`) | 上限 180 秒 |
| `save` | `write` | 必須 | `adviceId:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |

深さは 3、単位は 6。成功の `data` は `advice` ([ai.advice.read](#aiadviceread) と同じ形)。根の失敗は `child-failed`。

拒否の `code` は、`date` の形が違うときの `MEMORIA_INVALID_ARGUMENT` (`retryable` は 0) だけ。

| 入力・状況 | 期待結果 |
|---|---|
| LLM が 1 秒以内に答える | `succeeded` の応答一つ |
| ふだんのとき | 1 秒で `pending`。`save` が終わると push で終端が届く |
| Actio に届かない | `tasks` は `failed`、根は `succeeded`。タスク無しで書かれる |
| LLM が失敗 | 根は `failed`。前の助言が最新のまま残る |

| 切り替え | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、書き終わるまで答えない。成功は 200 と `advice`、失敗は 500 と `error` (理由) |
| 今の相手 | 画面 (`ui/ai/advice_screens.cpp`)。毎朝の分は、口を通らない |
| 変わったこと | どの頼み方でも、Actio に届かなければ、「タスクは読めなかった」と LLM に断って書く。前は 500 |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## C++ の版に無い口

| 口 | 扱い |
|---|---|
| `POST /api/ai/articles/{id}/share`、`POST /api/ai/articles/share/check`、`POST /api/ai/articles/{id}/unshare` | [hub-social.md](hub-social.md) に設計がある。TS の版にも実装は無い |
