# release-watch — 使っている道具の新しい版の見張り

GitHub、RSS、ページから新しい版を見つけ、変更点を日本語にまとめる。正本は `native/server/src/release_watch/`。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/ai/releases`) |
| `waitMs` | 1000 |

## release.config.read

| 項目 | 内容 |
|---|---|
| 目的 | 見張る先の設定を読む |
| 口 | `GET /api/release-watch/config` |
| 副作用 | なし |

要求の項目は無い。

成功は `200` で、設定そのもの。

| 項目 | 型 | 値域 |
|---|---|---|
| `defaultsVersion` | 整数 | 始めから入れておく一覧の版 |
| `enabled` | 真偽 | 毎日の巡回をするか |
| `refreshHour` | 整数 | 0〜23 |
| `versionsPerSource` | 整数 | 1〜10 |
| `sources` | 配列 | 40 件まで。`id` は重ならない |

`sources` の一つは `id` と `name` (80 文字まで)、`kind` (`github_releases`、`github_tags`、`rss`、`html`)、`url` (http(s)。`github_` のときは `https://github.com/<owner>/<repo>`)、`notesUrlTemplate` (URL か null)、`includePattern` (200 文字までの正規表現か null)、`enabled`。

| 入力・状況 | 期待結果 |
|---|---|
| 何も設定していない | 始めから入っている一覧 |

## release.config.replace

| 項目 | 内容 |
|---|---|
| 目的 | 見張る先の設定を置き換える |
| 口 | `PUT /api/release-watch/config` |
| 副作用 | 設定の全体を書き換える |

`release.config.read` と同じ形の全体を送る。`defaultsVersion` だけは省ける。

成功は `200` で、残した設定。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid release-watch config` | 0 | 形が合わない。`issues: { path, code, message, … }[]` に場所が入る | `issues` の場所を直す |

| 入力・状況 | 期待結果 |
|---|---|
| `sources` が 41 件 | 400、`issues` に `too_big` |
| 同じ `id` が 2 つ | 400、`duplicate source id` |

## release.digest.read

| 項目 | 内容 |
|---|---|
| 目的 | 見つけた版の一覧を読む |
| 口 | `GET /api/release-watch/digest` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { digest, busy }`。`digest` は `date, generatedAt, sources: { sourceId, sourceName, sourceKind, url, fetchedAt, entries, error }[]` か null。`entries` は `version, url, publishedAt, summaryJa, summarizedAt`。`busy` は巡回の途中か。

| 入力・状況 | 期待結果 |
|---|---|
| 一つの先が 401 を返した | その `error` に理由が入り、前の `entries` は残る |

## release.refresh

| 項目 | 内容 |
|---|---|
| 目的 | 今すぐ見に行く |
| 口 | `POST /api/release-watch/refresh` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 見つけた版と要約を残す。変更点の文を LLM に渡す |
| `timeoutMs` | 7200000。先 40 件を 4 件ずつ。1 件は、取得 90 秒と、要約 10 版 × 180 秒のうち 10 分で打ち切る。残った版は次の巡回が拾う (今の口と毎日の巡回は、先を 1 件ずつ) |
| `retainMs` | 3600000 |
| `durable` | `true`。版が一つ済むごとに残す。再起動の後は、残りを次の巡回が拾う |
| `cancel` | `cooperative` |
| 同時に進める数 | 1 (毎日の巡回も数える)。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `source` (query) | 文字列 | 任意 | 設定の `id`。省くと全部 |

### チェーンの形

```text
release-refresh
└─ source × 見張る先の数 (上限 40、並列 4)      新しい版を探す
   └─ summarize × 新しい版の数 (上限 10、深さ 3)   変更点を日本語にまとめる
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `source`。`key` は `sourceId` | - | 任意 | `found:整数, new:整数` | `source-unreachable` (再試行可)。理由の文は一覧の `error` に入る | 自分から、GitHub、フィード、ページ。`html` は LLM (`release_extract`) で版を読む | 2 秒、上限 690 秒 |
| `summarize`。`key` は版の名前 | - | 任意 | `version, summaryJa` | `llm-failed` (時間切れも。再試行可) | 自分から LLM (`release_summarize`) | 15 秒、上限 180 秒 |

- 深さは 3。単位の数は最大 256 に収める。新しい版が合わせて 215 を超える分は作らず、次の巡回に回す。
- 一つの先が失敗しても、ほかは止めない。前に見つけた版は残る。要約に失敗した版は、次の巡回でもう一度頼む。
- 数の上限で残した版があれば、一覧の `date` を進めない。毎日の巡回が、その日のうちに続きを拾う。要約に失敗した版もあるときは進める (何度も頼み直さない)。

### 応答とエラー

成功の `data` は `sources, unreachable, summarized, date`。調べた先、届かなかった先、頼んだ要約の数と、一覧の日付。一覧は [`release.digest.read`](#releasedigestread) で読む (先が 40 件だと 1 通に入らない)。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `unknown source` | 0 | 設定に無い `source` | 設定を読み直す |
| 409 `release crawl already running` (新しい口では `CHAIN_BUSY`) | 1 | 巡回の途中 | 終わるのを待つ |
| `already-running` (根の失敗) | 1 | 今の口か毎日の巡回が、先に始めていた | 終わるのを待つ |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 新しい版が無い | 要約せずに `succeeded` |
| 要約に 1 分かかる | 1 秒で `pending`。先ごとに push |
| 一つの先が 401 を返す | その `source` だけ `failed`、根は `succeeded` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 全部の先と要約が終わるまで答えない。先は 1 件ずつ、版も 1 つずつ (1 件の要約は 10 分まで)。済んだ分は、この口でも 1 つずつ残る |
| 今の相手 | `/ui/ai/releases` |
| 変わること | 1 秒で答え、先ごとに届き、済んだ分は残る |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |
