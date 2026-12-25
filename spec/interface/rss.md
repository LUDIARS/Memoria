# rss — RSS の購読、採点、要約、ダイジェスト

フィードを取りに行き、興味に合うかを LLM が点数にし、要約とその日のまとめを作る。正本は `native/server/src/rss/`。裏の巡回 (1 分ごとに、期限の来たものを確かめる) も同じ仕事を使う。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/rss`) |
| `waitMs` | 1000 |

## 行の形

- `Feed`: `id, url, kind, title, site_url, description, category, enabled, last_fetched_at, last_status, last_error, created_at`。`kind` は `rss`、`hatena`、`google_trends`。
- `Article`: `id, feed_id, guid, url, title, summary, author, image_url, meta_json, published_at, ai_score, ai_reason, ai_matched, ai_status, ai_summary, starred, read_at, notified_at, fetched_at, feed_title, feed_kind, feed_category`。`ai_score` は 0〜1 か null。
- `Digest`: `date, content, article_ids, created_at`。`content` は Markdown。1 日に 1 件で、作り直すと上書きする。

フィードの `url` は、外から届く番地だけを受ける。端末の中や社内の番地は断る。

## rss.preset.list

| 項目 | 内容 |
|---|---|
| 目的 | お勧めのフィードを一覧する |
| 口 | `GET /api/rss/presets` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { items: { label, url, kind, category, description }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| いつでも | 本体に入っている一覧 |

## rss.feed.discover

| 項目 | 内容 |
|---|---|
| 目的 | ページから、購読できるフィードを探す |
| 口 | `POST /api/rss/discover` |
| 副作用 | なし |
| `waitMs` | 10000。相手のページを 1 回、9 秒まで読む |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `url` | http(s) の URL | 必須 | 外から届く番地 |

成功は `200 { items: { url, title, kind, alreadyRegistered }[] }`。ページを開けないときも、失敗ではなく空の一覧になる。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `valid http(s) url required` | 0 | URL でない | 直す |
| 400 `url not allowed (internal/private address)` | 0 | 端末の中や社内の番地、または名前を引けない | 外から届く番地にする |

| 入力・状況 | 期待結果 |
|---|---|
| フィードの無いページ | `{ items: [] }` |
| 相手が答えない | `{ items: [] }` |

## rss.feed.list

| 項目 | 内容 |
|---|---|
| 目的 | 購読しているフィードを一覧する |
| 口 | `GET /api/rss/feeds` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { items: Feed[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 無い | `{ items: [] }` |

## rss.feed.create

| 項目 | 内容 |
|---|---|
| 目的 | フィードを購読する |
| 口 | `POST /api/rss/feeds` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 行を足し、すぐ取りに行く |
| `timeoutMs` | 340000。保存 1 秒、取得 20 秒、記事 40 件を 4 件ずつ 30 秒で 300 秒、余裕 |
| `retainMs` | 3600000 |
| `durable` | `true`。行は残る。取り残した分は次の巡回が拾う |
| `cancel` | `cooperative` |
| 同時に進める数 | 4 (取得の並列と同じ)。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `url` | http(s) の URL | 必須 | 外から届く番地 |
| `kind` | 文字列 | 任意 | `rss`、`hatena`、`google_trends`。ほかは URL から決める |
| `category` | 文字列 | 任意 | 40 文字で切る |

### チェーンの形

```text
rss-feed-create
├─ save                                         行を足す
├─ visit                         after save     フィードを取りに行く
└─ scoring                       after visit    採点をまとめる
   └─ score × 採点待ちの記事の数 (上限 40、並列 4)   点数を付ける
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `save` | - | 必須 | `feed:Feed` | `duplicate` (再試行不可) | 自分 | 0.01 秒、上限 1 秒 |
| `visit` | `save` | 任意 | `total:整数, newCount:整数, newIds:整数[]` | `feed-unreachable` (再試行可)、`feed-unreadable` (再試行不可)。失敗の文はフィードの行に残る | 自分から、フィードの置き場所 | 1 秒、上限 20 秒 |
| `scoring` の下の `score`。`key` は記事の `id` | - | 任意 | `score:0〜1 の小数の文字列か null, matched:文字列か null` | `llm-failed` (時間切れも)、`unreadable-answer` (再試行可) | 自分から LLM (`rss_score`) | 5 秒、上限 30 秒 |

- 深さは 3。単位の数は最大 44。
- 取得や採点に失敗しても、根は `succeeded`。購読はできていて、後の巡回がやり直すから。
- 記事が 40 件を超えたら、残りは次の採点に回す。

### 応答とエラー

成功の `data` は `feed:Feed`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `valid http(s) url required`、`url not allowed (internal/private address)` | 0 | `rss.feed.discover` と同じ | 同じ |
| 409 `already registered` | 0 | 今の口で、同じ `url` がある。チェーンでは `save` が `duplicate` で失敗する | 足さない |
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 相手がすぐ答え、記事が無い | `succeeded` の応答一つ |
| 取得に 3 秒かかる | 1 秒で `pending`。`save` の結果が入っている |
| 取得できない | `visit` は `failed`。採点する記事が無いので `scoring` は中身なしで終わり、根は `succeeded` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `200 { id, url, kind, category, queued: true }`。取得は裏へ積み、結果は `rss.feed.list` を読み直して知る。二重の登録は 409 `{ error: "already registered", duplicate: true }` |
| 今の相手 | `/ui/rss/feeds/add` |
| 変わること | 取れたかと、最初の記事の点数が届く |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## rss.feed.edit

| 項目 | 内容 |
|---|---|
| 目的 | 名前、分類、有効かを変える |
| 口 | `PATCH /api/rss/feeds/{id}` |
| 副作用 | 行を変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `enabled` | 真偽 | 任意 |  |
| `category` | 文字列 | 任意 | 40 文字で切る |
| `title` | 文字列 | 任意 | 200 文字で切る |

成功は `200 { ok: true, feed: Feed }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 止める | 次の巡回から取りに行かない |

## rss.feed.delete

| 項目 | 内容 |
|---|---|
| 目的 | 購読をやめる |
| 口 | `DELETE /api/rss/feeds/{id}` |
| 副作用 | フィードと、その記事を全部消す |

要求の項目は無い。

成功は `200 { ok: true, id }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 番号が数でない | 番号を直す |
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 2 回目 | 404 |

## rss.feed.refresh

| 項目 | 内容 |
|---|---|
| 目的 | 一つのフィードを、今すぐ取り直す |
| 口 | `POST /api/rss/feeds/{id}/refresh` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 記事を足し、点数を付ける |
| `timeoutMs` | 340000。`rss.feed.create` と同じ |
| `retainMs` | 3600000 |
| `durable` | `true` |
| `cancel` | `cooperative` |
| 同時に進める数 | 4。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
rss-feed-refresh
├─ visit                                        フィードを取りに行く
└─ scoring                       after visit    採点をまとめる。新しい記事があり、`auto_score` のときだけ中身がある
   └─ score × 採点待ちの記事の数 (上限 40、並列 4)   点数を付ける
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `visit` | - | 必須 | `total:整数, newCount:整数, newIds:整数[]` | `feed-unreachable` (再試行可)、`feed-unreadable` (再試行不可)。失敗の文はフィードの行に残る | 自分から、フィードの置き場所 | 1 秒、上限 20 秒 |
| `scoring` の下の `score`。`key` は記事の `id` | - | 任意 | `score:0〜1 の小数の文字列か null, matched:文字列か null` | `llm-failed` (時間切れも)、`unreadable-answer` (再試行可) | 自分から LLM (`rss_score`) | 5 秒、上限 30 秒 |

- 深さは 3。単位の数は最大 43。
- 採点に失敗しても、根は `succeeded`。

### 応答とエラー

成功の `data` は `feedId, ok, total, newCount, newIds, feed:Feed`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 新しい記事が無い | `succeeded`、`newCount: 0` |
| 10 件の採点に 15 秒かかる | 1 秒で `pending`。`visit` の結果が入っている |
| フィードが 500 を返す | `visit` と根が `failed` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 取得と、溜まっている記事 40 件までの採点が全部終わるまで答えない (最大 20 秒 + 30 秒 × 40)。取得に失敗しても 200 で `ok: false` |
| 今の相手 | `/ui/rss/feeds` |
| 変わること | 1 秒で答え、記事ごとの点数が届く |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## rss.round.run

| 項目 | 内容 |
|---|---|
| 目的 | 全部のフィードを取り直し、採点し、設定により要約して知らせる |
| 口 | `POST /api/rss/refresh` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 記事を足し、点数と要約を付け、端末に通知を出す |
| `timeoutMs` | 1000000。フィード 128 本を 8 本ずつ 20 秒で 320 秒、採点 40 件を 4 件ずつ 30 秒で 300 秒、要約 5 件 × 55 秒で 275 秒、通知 90 秒と余裕。設定で数が増えても延ばさない |
| `retainMs` | 3600000 |
| `durable` | `true`。取れた記事は残る。再起動で止まったら `interrupted` で、次の巡回が続きを拾う |
| `cancel` | `cooperative` |
| 同時に進める数 | 1 (裏の巡回も数える)。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
rss-round
├─ collect                                      取得をまとめる
│  └─ visit × 有効なフィードの数 (上限 128、並列 8)   フィードを取りに行く
├─ scoring                 after collect        採点をまとめる
│  └─ score × 採点待ちの記事の数 (上限 40、並列 4)    点数を付ける
├─ summarizing             after scoring        要約をまとめる
│  └─ article × 点の高い記事の数 (上限 5)            記事 1 つ
│     ├─ page                                        記事のページを読む
│     └─ summarize                                   要約を作る
└─ notify                  after summarizing    端末に知らせる
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `collect` の下の `visit`。`key` はフィードの `id` | - | 任意 | `total:整数, newCount:整数, newIds:整数[]` | `feed-unreachable` (再試行可)、`feed-unreadable` (再試行不可)。失敗の文はフィードの行に残る | 自分から、フィードの置き場所 | 1 秒、上限 20 秒 |
| `scoring` の下の `score`。`key` は記事の `id` | - | 任意 | `score:0〜1 の小数の文字列か null, matched:文字列か null` | `llm-failed` (時間切れも)、`unreadable-answer` (再試行可) | 自分から LLM (`rss_score`) | 5 秒、上限 30 秒 |
| `summarizing` の下の `article`。`key` は記事の `id` | - | 任意 | 子は [`rss.article.summarize`](#rssarticlesummarize) と同じ | `child-failed` | 自分から、記事のページと LLM (`rss_summarize`) | 15 秒、上限 55 秒 |
| `notify` | `summarizing` | 任意 | `notified:整数`。知らせた記事の数 | `storage-failed`。端末に届いたかは待たない | 自分から、端末のブラウザの通知サービス | 0.5 秒、上限 90 秒 |

- 深さは 4。単位の数は最大 188。フィードが 128 を超えたら、前に取ったのが古い順に選ぶ (今の口と裏の巡回も同じ)。
- どの単位が失敗しても、ほかは止めない。
- 設定 `auto_score`、`auto_summarize`、`notify_enabled` が切れている段は作らない。

### 応答とエラー

成功の `data` は `feeds, newArticles, scored, summarized, notified` (どれも整数)。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| フィードが無い | `succeeded`、全部 0 |
| 30 本で 20 秒かかる | 1 秒で `pending`。フィードごとに push |
| 1 本だけ答えない | その `visit` だけ 20 秒で `timed_out`、根は `succeeded` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 全部が終わるまで答えない。フィードは 8 本ずつ 20 秒まで待つので、100 本なら最大 4 分半と、採点と要約の分。動いている間にもう一度呼ぶと、断らずに `200 { …, skipped: true }` |
| 今の相手 | `/ui/rss` |
| 変わること | 1 秒で答え、フィードごとに届く。重なりは `CHAIN_BUSY` で分かる |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## rss.settings.read

| 項目 | 内容 |
|---|---|
| 目的 | 巡回と採点の設定を読む |
| 口 | `GET /api/rss/settings` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { enabled, poll_interval_minutes, auto_score, min_score_notify, notify_enabled, auto_summarize }`。既定は true、30、true、0.75、false、false。

| 入力・状況 | 期待結果 |
|---|---|
| 何も設定していない | 既定 |

## rss.settings.edit

| 項目 | 内容 |
|---|---|
| 目的 | 巡回と採点の設定を変える |
| 口 | `PATCH /api/rss/settings` |
| 副作用 | `app_settings` を変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `enabled`、`auto_score`、`notify_enabled`、`auto_summarize` | 真偽 | 任意 |  |
| `poll_interval_minutes` | 数 | 任意 | 四捨五入して 5 以上に寄せる |
| `min_score_notify` | 数 | 任意 | 0〜1 に寄せる |

成功は `200` で、変えた後の設定。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `body required` | 0 | 本文が無い | 直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ poll_interval_minutes: 1 }` | 5 になる |

## rss.article.list

| 項目 | 内容 |
|---|---|
| 目的 | 記事を一覧する |
| 口 | `GET /api/rss/articles` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `feed_id`、`min_score` | 数 | 任意 |  |
| `category`、`kind` | 文字列 | 任意 | フィードの分類と種類 |
| `unread`、`starred` | `1` | 任意 | `1` のときだけ絞る |
| `sort` | `score` | 任意 | 省くと新しい順 |
| `limit`、`offset` | 数 | 任意 | 既定 50 (1〜200)、0 |

成功は `200 { items: Article[] }`。全部の数は返さない。

| 入力・状況 | 期待結果 |
|---|---|
| `sort=score` | 点の高い順。点の無いものは後ろ |

## rss.article.mark-read

| 項目 | 内容 |
|---|---|
| 目的 | 読んだ印を付ける、外す |
| 口 | `POST /api/rss/articles/{id}/read` |
| 副作用 | `read_at` を変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `read` | 真偽 | 任意 | 既定 true |

成功は `200 { ok: true, id, read }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ read: false }` | 未読に戻る |

## rss.article.star

| 項目 | 内容 |
|---|---|
| 目的 | 星を付ける、外す |
| 口 | `POST /api/rss/articles/{id}/star` |
| 副作用 | `starred` を変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `starred` | 真偽 | 任意 | 省くと今と逆にする。出し直しで元に戻らないように、付けて送る |

成功は `200 { ok: true, id, starred }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 省いて 2 回送る | 元に戻る |

## rss.article.score

| 項目 | 内容 |
|---|---|
| 目的 | 一つの記事を採点し直す |
| 口 | `POST /api/rss/articles/{id}/score` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 点数を書き換える。記事の題名と概要を LLM に渡す |
| 使う相手 | 今は呼ぶ所が無い |
| `timeoutMs` | 35000。LLM の 30 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true` |
| `cancel` | `cooperative` |
| 同時に進める数 | 4。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
rss-article-score
└─ score                   LLM に聞く
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `score` | - | 必須 | `score:0〜1 の小数の文字列か null, matched:文字列か null` | `llm-failed` (時間切れも)、`unreadable-answer` (再試行可) | 自分から LLM (`rss_score`) | 5 秒、上限 30 秒 |

- 深さは 2。単位の数は 2。
- 興味を一つも登録していなければ、LLM を呼ばずに `score: null` で成功にする。

### 応答とエラー

成功の `data` は `id, score, article:Article`。`score` と記事の `ai_score` は文字列か null。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 興味が無い | `succeeded`、`score: null` |
| 5 秒かかる | 1 秒で `pending`、点は push で届く |
| LLM が使えない | `score` と根が `failed` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 終わるまで最大 30 秒答えない。採点に失敗しても 200 で `score: null` を返し、理由は記事の `ai_reason` に入る |
| 今の相手 | なし |
| 変わること | 失敗が `failed` で分かる |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## rss.article.summarize

| 項目 | 内容 |
|---|---|
| 目的 | 記事を読んで要約する |
| 口 | `POST /api/rss/articles/{id}/summarize` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 要約を残す。記事の本文 (6000 文字まで) を LLM に渡す |
| `timeoutMs` | 60000。ページの 15 秒と LLM の 40 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true` |
| `cancel` | `cooperative` |
| 同時に進める数 | 4。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
rss-article-summarize
├─ page                     記事のページを読む
└─ summarize                要約を作る。page が終わってから始まる
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `page` | - | 任意 | `length:整数` | `page-unreachable` (再試行可)。失敗したら、フィードの概要だけで要約する | 自分から、記事のページ | 1 秒、上限 15 秒 |
| `summarize` | - | 必須 | `summary:文字列` | `llm-failed` (時間切れも)、`empty-answer` (再試行可) | 自分から LLM (`rss_summarize`) | 10 秒、上限 40 秒 |

- 深さは 2。単位の数は 3。
- `page` は任意なので、失敗しても `summarize` を始める。

### 応答とエラー

成功の `data` は `id, summary, article:Article`。記事の `ai_score` は文字列か null。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 作った要約がある | 作り直す |
| 10 秒かかる | 1 秒で `pending`、要約は push で届く |
| LLM が使えない | `summarize` と根が `failed` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 終わるまで最大 55 秒答えない。失敗は 502 `要約の生成に失敗しました` で、理由は返さない |
| 今の相手 | `/ui/rss` |
| 変わること | 1 秒で答え、失敗の理由が分かる |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## rss.digest.read

| 項目 | 内容 |
|---|---|
| 目的 | 最後のダイジェストを読む |
| 口 | `GET /api/rss/digest` |
| 副作用 | なし |
| 使う相手 | `browser`、`concordia` (画面の部品。4 秒で諦める) |

要求の項目は無い。

成功は `200 { digest: Digest }`。無ければ null。

| 入力・状況 | 期待結果 |
|---|---|
| 一度も作っていない | `{ digest: null }` |

## rss.digest.make

| 項目 | 内容 |
|---|---|
| 目的 | 点の高い記事から、その日のまとめを作る |
| 口 | `POST /api/rss/digest` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | その日の `Digest` を書き換える |
| `timeoutMs` | 95000。LLM の 90 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true` |
| `cancel` | `cooperative` |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
rss-digest
├─ select                    36 時間の中から 15 件選ぶ
└─ compose   after select    まとめを書いて残す
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `select` | - | 必須 | `articles:{ id, title, score }[]`。`score` は文字列か null | `no-material` (再試行不可) | 自分 | 0.05 秒、上限 5 秒 |
| `compose` | `select` | 必須 | なし。まとめは `data` にある | `llm-failed` (時間切れも)、`empty-answer` (再試行可) | 自分から LLM (`rss_digest`) | 20 秒、上限 90 秒 |

- 深さは 2。単位の数は 3。

### 応答とエラー

成功の `data` は `digest:Digest`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `ダイジェストの素材になる記事がありません` | 0 | 今の口で、36 時間の記事が無い。チェーンでは `select` が `no-material` で失敗する | フィードを取り直す |
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 素材が無い | `select` が `no-material` で `failed`、`compose` は `skipped` |
| 20 秒かかる | 1 秒で `pending`。選んだ記事が見える |
| LLM が使えない | `compose` と根が `failed`。前の `Digest` は残る |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 終わるまで最大 90 秒答えない。LLM の失敗は 500 `Internal Server Error` (`text/plain`)、LLM の答えが空のときは、素材が無いときと同じ 400 |
| 今の相手 | `/ui/rss`、`discord` (Memoria の中の Bot) |
| 変わること | 失敗の種類を分けて返す |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## rss.discord.post

| 項目 | 内容 |
|---|---|
| 目的 | ダイジェストを Discord に投稿する |
| 口 | `POST /api/rss/discord-post` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | Discord に投稿する。その日のダイジェストが無ければ作る |
| `timeoutMs` | 130000。ダイジェスト 95 秒と、投稿の余裕 |
| `retainMs` | 3600000 |
| `durable` | `true`。投稿したかを残し、`interrupted` の後に黙って出し直さない |
| `cancel` | `cooperative` |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
rss-discord-post
├─ digest                    その日のまとめを用意する
└─ post      after digest    Discord に投稿する
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `digest` | - | 必須 | `date:文字列` | [`rss.digest.make`](#rssdigestmake) と同じ | 自分 (`rss.digest.make`) | 0.01 秒、上限 95 秒 |
| `post` | `digest` | 必須 | なし | `bot-not-ready` (再試行可)、`news-disabled` (再試行不可。設定で切ってある)、`discord-refused` (再試行可、`unknown`) | 自分の Bot から Discord | 1 秒、上限 30 秒 |

- 深さは 3 (`digest` の下に `select` と `compose` が付く)。単位の数は最大 5。

### 応答とエラー

成功の `data` は `digestPosted:真偽, trendingPosted:真偽`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 502 `not_ready` | 1 | 今の口で、Bot がつながっていない。チェーンでは `post` が失敗する | つながるのを待つ |
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| その日のまとめがある | すぐ投稿して `succeeded` |
| まとめを作るのに 20 秒かかる | 1 秒で `pending` |
| Bot がつながっていない | `post` と根が `failed`、`bot-not-ready` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 終わるまで答えない。`200 { ok, digestPosted, trendingPosted }`、失敗は 502 で `not_ready` など |
| 今の相手 | `/ui/rss` |
| 変わること | 1 秒で答え、どちらで止まったかが分かる |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## rss.interest.list

| 項目 | 内容 |
|---|---|
| 目的 | 採点に使う興味を一覧する |
| 口 | `GET /api/rss/interests` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { items: { id, label, prompt, weight, enabled, created_at }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 無い | 採点は飛ばされる |

## rss.interest.create

| 項目 | 内容 |
|---|---|
| 目的 | 興味を足す |
| 口 | `POST /api/rss/interests` |
| 副作用 | 行を足す |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `label` | 文字列 | 必須 | 80 文字で切る |
| `prompt` | 文字列 | 必須 | 1000 文字で切る |
| `weight` | 数 | 任意 | 点に掛ける重み |

成功は `200 { id, label, prompt }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `label and prompt required` | 0 | どちらかが空 | 直す |

| 入力・状況 | 期待結果 |
|---|---|
| 同じ `label` を 2 回 | 2 行できる |

## rss.interest.edit

| 項目 | 内容 |
|---|---|
| 目的 | 興味を直す |
| 口 | `PATCH /api/rss/interests/{id}` |
| 副作用 | 行を変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `label`、`prompt`、`weight`、`enabled` | 文字列、数、真偽 | 任意 | 型の合わないものは無視する |

成功は `200 { ok: true, id }`。無い番号でも `ok` を返す。404 にするように直す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 番号が数でない | 番号を直す |

| 入力・状況 | 期待結果 |
|---|---|
| 無い番号 | 今は 200 |

## rss.interest.delete

| 項目 | 内容 |
|---|---|
| 目的 | 興味を消す |
| 口 | `DELETE /api/rss/interests/{id}` |
| 副作用 | 行を消す |

要求の項目は無い。

成功は `200 { ok: true, id }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 番号が数でない | 番号を直す |
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 2 回目 | 404 |

## rss.rescore

| 項目 | 内容 |
|---|---|
| 目的 | 全部の点数を消して、付け直す |
| 口 | `POST /api/rss/rescore` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 全部の記事の点数を消す。付け直すのは 200 件まで |
| `timeoutMs` | 1560000。200 件を 4 件ずつ 30 秒で 1500 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true`。付いた点は残る |
| `cancel` | `cooperative` |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
rss-rescore
├─ reset                                      点数を消す
└─ scoring                 after reset        採点をまとめる
   └─ score × 記事の数 (上限 200、並列 4)     点数を付ける
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `reset` | - | 必須 | `articles:整数` | `storage` (再試行可) | 自分 | 0.1 秒、上限 5 秒 |
| `scoring` の下の `score`。`key` は記事の `id` | - | 任意 | `score:0〜1 の小数の文字列か null, matched:文字列か null` | `llm-failed` (時間切れも)、`unreadable-answer` (再試行可) | 自分から LLM (`rss_score`) | 5 秒、上限 30 秒 |

- 深さは 3。単位の数は最大 203。
- 200 件より古い記事は、点の無いまま残る。

### 応答とエラー

成功の `data` は `scored:整数, failed:整数`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 記事が無い | `succeeded`、0 |
| 200 件ある | 1 秒で `pending`、記事ごとに push |
| 途中で LLM が止まる | そこから後の `score` が `failed`、根は `succeeded` |
| 裏で採点している記事がある | その記事は飛ばす。二度は採点しない |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `200 { ok: true, queued: true }` をすぐ返し、終わりは分からない。採点は 1 件ずつ |
| 今の相手 | `/ui/rss` |
| 変わること | 進み具合が届く |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |
