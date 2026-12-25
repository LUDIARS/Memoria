# clever-search — 記録をまとめて探す API

Memoria に溜まった記録と Actio のタスクを言葉で探し、決まった形の報告にまとめる。LLM は使わない。
仕組みは [feature/clever-search.md](../feature/clever-search.md)、表は [data/clever-search.md](../data/clever-search.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版)。報告の中の `version` は 1 |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手)。会話や日記を含むので、応答は溜めさせない |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

報告は、作るたびに一つ増える。直す口と消す口は無い。元の記録を消しても、前の報告の抜き書きは残る。

## search.report.create

言葉で探して報告を作る。前に作ったものがあれば、それを返す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、記録とタスクをまとめて探す |
| 口 | `POST /api/clever-search`。チェーン |
| 副作用 | 作った報告を一つ覚える。覚えたものを返すときは無い |
| `timeoutMs` | 25000。Actio の 15 秒に、集計と保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 同じ言葉は 1 つで、二つ目は[相乗り](common.md#相乗り)する。全体では 4 つまで。超えたら `CHAIN_BUSY` |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `query` | 文字列 | 必須 | そろえた後で 1〜120 字。全角と半角、大文字と小文字、続く空白の違いは無くす |
| `refresh` | 真偽 | 任意 | `true` なら、覚えたものを使わずに作り直す |

空白で分けた言葉を、全部含む記録だけが当たる。どの言葉も 3 字以上なら全文検索、短い言葉があれば部分一致で探す。

### チェーンの形

```text
clever-search
├─ hits                          当たった記録を集める
│  ├─ documents                  手元の索引     ┐ 並列
│  └─ tasks                      Actio のタスク ┘
└─ report        after hits      報告を組み立てて覚える
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `hits` | - | 必須 | なし。子をまとめるだけ | `child-failed` | 自分 | 子による |
| `documents` | - | 必須 | `hits:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |
| `tasks` | - | 任意 | `hits:整数` | `actio-unavailable` (再試行可、`none`) | `actio` の `GET /api/tasks` | 1 秒、上限 15 秒 |
| `report` | `hits` | 必須 | `reportId:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |

深さは 3、単位は最大 5。覚えたものを返すときは、単位を足さずに根だけで `succeeded` にする。

### 応答とエラー

成功の `data` は次の形。`pending` の間は入れない。

| 応答 | 型 | 内容 |
|---|---|---|
| `reportId` | 整数 | 覚えた番号 |
| `cached` | 真偽 | 覚えたものを返したか |
| `retrievalElapsedMs` | 整数 | この要求に掛かった時間 |
| `report` | オブジェクト | [報告の形](#報告の形)。当たった記録の全部が入って大きいので、`ctx` を付けたときは入れない。`reportId` で [search.report.read](#searchreportread) から読む |

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `query` か `refresh` の形が違う | 要求を直す |
| `CHAIN_BUSY` | 1 | 4 つを超えた | 時間を置いて出し直す |

根の失敗は `child-failed`。失敗した報告は覚えない。

| 入力・状況 | 期待結果 |
|---|---|
| 前に探した言葉 | `succeeded` の応答一つ。`cached: true` |
| Actio が遅い | 1 秒で `pending`。`documents` が先に終わり、`report` の後に push で終端が届く |
| Actio に届かない | `tasks` は `failed`、根は `succeeded`。手元の記録だけの報告になり、`unavailable` に `task` が入る。次に同じ言葉で探すと、作り直す |
| 当たる記録が無い | `totalHits` は 0。空の報告も覚える |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 同じ path。終わるまで答えず、`200` で上の `data` を返す |
| 今のエラー | `400 query must be a string`、`query is required`、`query must be 120 characters or fewer`、`refresh must be a boolean`。覚えた報告が壊れているときは `500` |
| 今の相手 | 画面 (`ui/clever_search/screens.cpp`) |
| 変わること | Actio の失敗が、理由と一緒に届く |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## search.report.list

`GET /api/clever-search/reports`。単発、副作用なし。覚えた報告の見出しを、新しい順に返す。引用した本文は返さない。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit` | 数 | 任意 | 1〜100 の 10 進の整数。既定 20。頭の `0` や符号は断る |

応答は `items[]`。一件は `id`、`query`、`totalHits`、`searchElapsedMs`、`createdAt` (UTC の ISO)。
`limit` の形が違えば `400 limit must be an integer from 1 to 100`。

## search.report.read

`GET /api/clever-search/reports/{id}`。単発、副作用なし。応答は [search.report.create](#searchreportcreate) の `data` と同じ形で、`cached` は `true`。

| エラー | 条件 |
|---|---|
| `400 invalid report id` | `id` が 1 以上の整数でない |
| `404 report not found` | 報告が無い |

### 報告の形

| 項目 | 型 | 内容 |
|---|---|---|
| `version` | 整数 | 1。違う版の報告は読めず、`500` になる |
| `query`、`normalizedQuery` | 文字列 | 書かれたままの言葉と、そろえた言葉 |
| `totalHits`、`searchElapsedMs` | 整数 | 当たった数、探すのに掛かった時間 |
| `summary` | 文字列 | 決まった文で書いた全体のまとめ |
| `firstOccurredAt`、`lastOccurredAt` | 文字列か `null` | 一番古い時刻と新しい時刻。当たりが無ければ `null` |
| `categories[]` | 配列 | 当たりのあった種類だけ。`key`、`label`、`count`、`summary`、`firstOccurredAt`、`lastOccurredAt`、`sourceBreakdown[]` (`sourceType`、`count`)、`representatives[]`、`citations[]` |
| `unavailable[]` | 配列 | 届かずに入れられなかった種類。今は `task` だけ。全部そろっていれば、項目が無い |
| `timeline[]` | 配列 | `month` (`YYYY-MM` か `日時不明`) と `count` |
| `createdAt` | 文字列 | UTC の ISO |

`categories[].key` は `development`、`conversation`、`knowledge`、`reflection`、`action`。`representatives` は 5 件までを無作為に選ぶ。
`citations` は当たりの全部で、数の上限は無い。一件は `sourceType`、`sourceId`、`sourceSubtype` (あるときだけ)、`title`、`occurredAt`、
`excerpt` (言葉の前後 110 字ずつ)、`score`。

## C++ の版に無い口

無い。TS の版の口は、全部ある。
