# misc — 傾向 / おすすめ / 稼働 / 行列 / 運行 / 目標 / Tendentia

どの領域の文書にも入らない、読み取りの多い口。正本は `native/server/src/` の `trends/`、`recommendations/`、`uptime/`、`staleness/`、`jobs/`、`rail_status/`、`roadmap/`、`tendentia/`。

- 外部のチャット (`/api/external-chat*`) は [extension.md](extension.md) にある。
- 行動の記録 (`/api/activity/*`) は [activity.md](activity.md) にある。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `既知の端末`。違うものは各節に書く |
| 使う相手 | `browser` |
| `waitMs` | 1000 |

## category.list

| 項目 | 内容 |
|---|---|
| 目的 | しおりの分類を一覧する |
| 口 | `GET /api/categories` |
| 副作用 | なし |
| 使う相手 | `browser`、`mcp` |

要求の項目は無い。

成功は `200 { items }`。分類と件数。

| 入力・状況 | 期待結果 |
|---|---|
| しおりが無い | `{ items: [] }` |

## trend.category.read

| 項目 | 内容 |
|---|---|
| 目的 | 多い分類を見る |
| 口 | `GET /api/trends/categories` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `days` | 数 | 任意 | 既定 30。±20000 に寄せる。数でなければ既定 |

成功は `200 { items: { category, count }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 記録が無い | `{ items: [] }` |

## trend.category.compare

| 項目 | 内容 |
|---|---|
| 目的 | 前の期間と比べて増えた分類を見る |
| 口 | `GET /api/trends/category-diff` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `days` | 数 | 任意 | 既定 7。±20000 に寄せる。数でなければ既定 |

成功は `200 { items: { category, current, previous, delta }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 記録が無い | `{ items: [] }` |

## trend.timeline.read

| 項目 | 内容 |
|---|---|
| 目的 | 日ごとの保存と閲覧の数を見る |
| 口 | `GET /api/trends/timeline` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `days` | 数 | 任意 | 既定 30。±20000 に寄せる。数でなければ既定 |

成功は `200 { items: { date, saves, accesses }[] }`。記録の無い日も 0 で入る。

| 入力・状況 | 期待結果 |
|---|---|
| `days=30` | 30 日分 |

## trend.domain.read

| 項目 | 内容 |
|---|---|
| 目的 | しおりから開いたドメインを見る |
| 口 | `GET /api/trends/domains` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `days` | 数 | 任意 | 既定 30。±20000 に寄せる。数でなければ既定 |

成功は `200 { items: { domain, hits }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 記録が無い | `{ items: [] }` |

## trend.visit.read

| 項目 | 内容 |
|---|---|
| 目的 | 閲覧の記録のドメインを見る |
| 口 | `GET /api/trends/visit-domains` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `days` | 数 | 任意 | 既定 30。±20000 に寄せる。数でなければ既定 |

成功は `200 { items: { domain, visits, urls, last_seen_at }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 記録が無い | `{ items: [] }` |

## trend.work.read

| 項目 | 内容 |
|---|---|
| 目的 | 日ごとの作業の時間を見る |
| 口 | `GET /api/trends/work-hours` |
| 副作用 | なし |
| 使う相手 | `browser`、`genius` |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `days` | 数 | 任意 | 既定 30。±20000 に寄せる。数でなければ既定 |

成功は `200 { items: { date, minutes:数か null }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 日記の無い日 | `minutes` は null |

## trend.keyword.read

| 項目 | 内容 |
|---|---|
| 目的 | 最近の題名の言葉を見る |
| 口 | `GET /api/trends/keywords` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `days` | 数 | 任意 | 既定 30。±20000 に寄せる。数でなければ既定 |

成功は `200 { items: { word, count }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 記録が無い | `{ items: [] }` |

## trend.walking.read

| 項目 | 内容 |
|---|---|
| 目的 | 位置の記録から、歩いた時間と居た場所を見る |
| 口 | `GET /api/trends/gps-walking` |
| 副作用 | なし |
| 使う相手 | `browser`、`genius` |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `days` | 数 | 任意 | 既定 30。±20000 に寄せる。数でなければ既定 |

成功は `200 { items: { date, distance_km, walking_distance_km, walking_minutes, travel_minutes, home_minutes, away_minutes, away_moving_minutes, away_places: { name, minutes }[], away_unknown_minutes }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 位置の記録が無い日 | 全部 0 |

## trend.github.read

| 項目 | 内容 |
|---|---|
| 目的 | 見張っているリポのコミットを数える |
| 口 | `GET /api/trends/github`。チェーンは、同じ path の `POST` で始める |
| 答え方 | [チェーン](chain.md) |
| 副作用 | なし。結果をメモリに 5 分控える |
| `timeoutMs` | 90000。リポを 8 件ずつ、1 件 10 秒まで、合わせて 80 秒までと余裕。間に合わなかったリポは失敗にする |
| `retainMs` | 3600000 |
| `durable` | `false` |
| `cancel` | `cooperative` |
| 同時に進める数 | 2。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `days` | 数か、数の文字列 | 任意 | 既定 30。±20000 に寄せる。数でなければ既定 |

### チェーンの形

```text
github-trend
└─ repo × 見張っているリポの数 (上限 200、並列 8)   コミットを数える
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `repo`。`key` はリポの名前 | - | 任意 | `repo:文字列, count:整数, samples:{ sha, message }[]` | `github-refused` (再試行不可)、`github-unreachable` (再試行可) | 自分から GitHub の `/repos/{repo}/commits` | 0.5 秒、上限 10 秒 |

- 深さは 2。単位の数は最大 201。控えがあれば、単位を作らずに答える。
- 一つのリポが失敗しても、ほかは止めない。どのリポも読めなければ、根は `github-unavailable` (再試行可)。
- 読めないリポがあった答えは、控えない。

### 応答とエラー

成功の `data` は `enabled:真偽, total:整数, failed:整数, repos:{ repo, count, samples }[], series:{ date, count }[]`。`failed` は読めなかったリポの数。日付は UTC。使う人とリポを設定していなければ `enabled: false, reason: "github_not_configured"`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `CHAIN_BUSY` | 1 | 同時の上限 | 待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 控えがある | `succeeded` の応答一つ |
| リポが 10 で 5 秒かかる | 1 秒で `pending`、リポごとに push |
| 一つのリポが 404 | その `repo` だけ `failed`、根は `succeeded` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | リポを順番に聞き、全部終わるまで最大 60 秒答えない。失敗も `200 { enabled: true, error, total: 0, repos: [], series: [] }` |
| 今の相手 | `/ui/trends/commits` |
| 変わること | 届いたリポから見える。一つの失敗で全部が 0 にならない |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## recommendation.read

| 項目 | 内容 |
|---|---|
| 目的 | 最後にできたおすすめを読む |
| 口 | `GET /api/recommendations` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { available, running, run, items, not_useful_items }`。

- `run`: `id, started_at, finished_at, result_count, duration_ms, model_sonnet, model_opus`。まだ無ければ null。
- `items`: `url, title, why, expected_value, agent_kinds, axis` の配列。`axis` は `stagnation` か `news_antenna`。
- `not_useful_items`: `id, stable_key, title, url, reason, created_at, updated_at` の配列。
- 使えないとき (仕事が LLM に割り当てられていない、鍵が無い) は `available: false` と `reason` を返し、`running` は無い。

| 入力・状況 | 期待結果 |
|---|---|
| 一度も作っていない | `run: null, items: []` |

## recommendation.refuse

| 項目 | 内容 |
|---|---|
| 目的 | 役に立たなかったおすすめを残し、次から出さない |
| 口 | `POST /api/recommendations/not-useful` |
| 副作用 | 行を足す。同じ `url` は書き換える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `title` | 文字列 | 必須 | 1〜300 文字 |
| `url` | 文字列 | 必須 | http(s)。2000 文字まで |
| `reason` | 文字列 | 必須 | 1〜1000 文字 |

成功は `200 { ok: true, item }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `title, url, reason are required` | 0 | どれかが空 | 要求を直す |
| 400 `input is too long`、`url is invalid`、`url must use http or https` | 0 | 長さか URL の形 | 同じ |

| 入力・状況 | 期待結果 |
|---|---|
| 同じ `url` を 2 回 | 1 件のまま、理由が新しくなる |

## recommendation.run

| 項目 | 内容 |
|---|---|
| 目的 | 記録を 8 つの見方で調べ、おすすめを作る |
| 口 | `POST /api/recommendations/run` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | `recommendation_runs` に行を足す。記録の抜き書きを LLM に渡す |
| `timeoutMs` | 6060000。調べる 50 分と、まとめる 50 分と、余裕 1 分 |
| `retainMs` | 3600000 |
| `durable` | `true`。できた行は残る。再起動したら `interrupted` にし、行も `error` にする |
| `cancel` | `cooperative`。動いている LLM を止める |
| 同時に進める数 | 1。取り消した回が止まりきるまでは重なり、4 を超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `force` | 真偽 | 任意 | 動いているものを取り消して作り直す |

### チェーンの形

```text
recommendation
├─ analyses                       調べる段をまとめる
│  └─ analyst × 8 (並列)          一つの見方で記録を調べる
└─ synthesis    after analyses    まとめて、おすすめを選ぶ
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `analyses` | - | 必須 | なし | なし。子が全部失敗しても `succeeded` | 自分 | 子による |
| `analyst`。`key` は見方の名前 (`browser_history`、`bookmarks`、`git_commits`、`claude_prompts`、`games_apps`、`notes_digs`、`news`、`ai_articles`) | - | 任意 | `input_summary:文字列, characters:整数`。調べた文は `trace` に入れず、行に残す | `llm-failed` (再試行可。期限切れも含む) | 自分から LLM (`recommendation_agent`) | 3 分、上限 50 分 |
| `synthesis` | `analyses` | 必須 | `items:整数` | `llm-failed` (同じ) | 自分から LLM (`recommendation_synthesize`) | 3 分、上限 50 分 |

- 深さは 3。単位の数は 11。
- 一つの見方が失敗しても、ほかは止めず、残りでまとめる。8 つとも失敗しても、今の口と同じにまとめへ進む。
- まとめの返事が読めなければ、おすすめは 0 件で `succeeded` になる。
- 動いているものがあれば、そこへ相乗りする。今の口、Discord の Bot の頼みで作っているものにも相乗りできる。
- `force` なら、動いているものを取り消して作り直す。取り消されたほうのチェーンは `failed` (`superseded`) で終わる。`recommendation.cancel` で止めたときも同じ。
- 相乗りできないもの (`force` で始めたものと、Discord への投稿のために作っているもの) が動いていて、`force` を付けなければ、`failed` (`busy`、再試行可) で終わる。
- 途中の結果は、どこまで進んだかを見せるためだけに使う。

### 応答とエラー

成功の `data` は `run_id:整数, result_count:整数`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `… が AI に設定されていません`、`OpenAI API key が未設定です` | 0 | 仕事に LLM が割り当てられていない | 設定で割り当てる |
| 409 `already_running` (チェーンでは相乗りするか、`busy` で終わる) | 1 | 動いているものがある | `force` を付けるか、`recommendation.cancel` の後で出し直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 記録が少なく 1 秒で終わる | `succeeded` の応答一つ |
| 調べるのに 3 分かかる | 1 秒で `pending`。見方が一つ終わるごとに push |
| `news` だけ失敗する | `news` は `failed`、残りでまとめて `succeeded` |
| 途中で再起動する | `interrupted`。すぐ作り直せる |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `200 { ok, started, forced }` をすぐ返し、終わりは `recommendation.read` を読み直して知る。途中で再起動した行は、次の起動で `error` (`interrupted by restart`) になる |
| 今の相手 | `/ui/ai/recommend`、`discord` (Memoria の中の Bot) |
| 変わること | 進み具合と失敗が届く |
| 並べて動かす間 | 呼ぶ側がすべて新しい口へ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## recommendation.cancel

| 項目 | 内容 |
|---|---|
| 目的 | 作っているおすすめを取り消す。新しい口では `CancelChain` に置き換える |
| 口 | `POST /api/recommendations/cancel` |
| 副作用 | `running` の行を全部 `cancelled` にし、動いている LLM も止める |
| 使う相手 | 今は呼ぶ所が無い |

要求の項目は無い。

成功は `200 { ok: true, dbCancelled:整数, hadInFlight:真偽 }`。

| 入力・状況 | 期待結果 |
|---|---|
| 何も動いていない | `dbCancelled: 0` |

## recommendation.run.list

| 項目 | 内容 |
|---|---|
| 目的 | 作った記録を新しい順に読む |
| 口 | `GET /api/recommendations/runs` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit` | 数 | 任意 | 既定 30。上限が無いので、200 に寄せるように直す |

成功は `200 { items: { id, started_at, finished_at, status, error, model_sonnet, model_opus, duration_ms, result_count }[] }`。`status` は `running`、`done`、`error`、`cancelled`。

| 入力・状況 | 期待結果 |
|---|---|
| 一度も作っていない | `{ items: [] }` |

## recommendation.run.read

| 項目 | 内容 |
|---|---|
| 目的 | 一回分の記録と、見方ごとの調べた文を読む |
| 口 | `GET /api/recommendations/runs/{id}` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

要求の項目は無い。

成功は `200 { run, items, logs }`。`logs` は `agents: { kind, label, input_summary, output, error? }[]` と `synthesis: { input_agent_count, output }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 番号が正の数でない | 番号を直す |
| 404 `not_found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 終わった番号 | `logs` に 8 件 |

TS の版にあった `POST /api/recommendations/dismiss` と `DELETE /api/recommendations/dismissals` は、C++ の版には無い。役に立たなかったものは `recommendation.refuse` で残す。

## uptime.event.list

| 項目 | 内容 |
|---|---|
| 目的 | 起動と停止の記録を新しい順に読む |
| 口 | `GET /api/events` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い (画面は `/api/worklog/server-events` を使う) |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit` | 数 | 任意 | 既定 200。上限が無いので、1000 に寄せるように直す |

成功は `200 { items: { id, type, occurred_at, ended_at, duration_ms, details_json, details }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 起動した直後 | `type: "start"` が先頭 |

## uptime.read

| 項目 | 内容 |
|---|---|
| 目的 | 最後に動いていた時刻を読む |
| 口 | `GET /api/uptime` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { heartbeat: { server_started_at, last_heartbeat_at, pid }, downtime_threshold_ms }`。

| 入力・状況 | 期待結果 |
|---|---|
| 動いている間 | `last_heartbeat_at` が進む |

## staleness.read

| 項目 | 内容 |
|---|---|
| 目的 | 天気と乗車の記録が新しくなったかを、軽く確かめる |
| 口 | `GET /api/staleness` |
| 認証と認可 | `同じ端末` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

要求の項目は無い。

成功は `200 { weather, transit_rides, served_at }`。印は `<最新>-<件数>` の文字列で、前と違えば読み直す。

| 入力・状況 | 期待結果 |
|---|---|
| 天気を取り直した | `weather` が変わる |

## queue.depth.read

| 項目 | 内容 |
|---|---|
| 目的 | 要約の仕事が溜まっているかを見る |
| 口 | `GET /api/queue` |
| 認証と認可 | `同じ端末` |
| 副作用 | なし |
| 使う相手 | `desktop` (デスクトップの常駐) |

要求の項目は無い。

成功は `200 { depth, running }`。`depth` は動いているものと待っているものの数。

| 入力・状況 | 期待結果 |
|---|---|
| 空 | `{ depth: 0, running: false }` |

## queue.item.list

| 項目 | 内容 |
|---|---|
| 目的 | 裏の仕事の一覧と、終わったものを見る |
| 口 | `GET /api/queue/items` |
| 認証と認可 | `同じ端末` |
| 副作用 | なし |

要求の項目は無い。

成功は `200` で、行列の名前 (`summary`、`wordcloud`、`dig`、`diary`、`weekly`、`domain`、`page`、`meal`、`ai_analysis`) ごとに `{ depth, running, items, history }`。古い読み手のため、`summary` の中身を外側にも並べる。アプリの分類の行列は入っていない。行列はメモリの上だけにあり、再起動で消える。

| 入力・状況 | 期待結果 |
|---|---|
| 要約が動いている | `summary.running: true` |

## rail.status.read

| 項目 | 内容 |
|---|---|
| 目的 | 関東の電車の乱れを見る |
| 口 | `GET /api/rail-status/kanto` |
| 認証と認可 | `同じ端末` |
| 副作用 | なし。取りに行くのは裏の決まった間隔の仕事で、この口は控えを返すだけ |
| 使う相手 | 今は呼ぶ所が無い |

要求の項目は無い。

成功は `200 { version, source, sourceUrl, status, fetchedAt, sourceUpdatedAt, stale, error, lines }`。`lines` は `id, name, company, status, detail, url, disrupted` の配列。取れていないときも 200 で、`stale: true` と `error: "source_fetch_failed"` を返す。

| 入力・状況 | 期待結果 |
|---|---|
| 起動した直後 | `fetchedAt: null, stale: true` |

## goal.public.list

| 項目 | 内容 |
|---|---|
| 目的 | 公開している目標を読む |
| 口 | `GET /api/public-goals` |
| 認証と認可 | `同じ端末` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { goals: { id, title, accent, summary, members: { repo, mediumTermTarget }[] }[] }`。`visibility: "public"` のものだけ。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 503 `public roadmap source is missing: …`、`roadmaps[…] …` | 0 | 元のファイルが無い、または形が違う。文に端末の path が入る | `LUDIARS_ROOT` か `LUDIARS_PAGES_SERVICES_PATH` を直す |

| 入力・状況 | 期待結果 |
|---|---|
| ファイルが無い | 503 |

## roadmap.read

| 項目 | 内容 |
|---|---|
| 目的 | 各リポの計画を集めて見る |
| 口 | `GET /api/roadmaps` |
| 認証と認可 | `同じ端末` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `month` | `YYYY-MM` | 任意 | 既定は今月 |

成功は `200 { generated, root, month, calendarMonth, availableMonths, count, lines, errors }`。読めないリポは `errors: { repo, message }[]` に入れ、ほかは返す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `month must be YYYY-MM` | 0 | 形が違う | 直す |
| 503 `LUDIARS_ROOT が存在しません: …` | 0 | 置き場所が無い | `LUDIARS_ROOT` を直す |

| 入力・状況 | 期待結果 |
|---|---|
| 一つのリポの JSON が壊れている | `errors` に 1 件、残りは返る |

## tendentia.summary.read

| 項目 | 内容 |
|---|---|
| 目的 | Tendentia が集めた流行の要約を見る |
| 口 | `GET /api/tendentia/summary` |
| 認証と認可 | `同じ端末` |
| 副作用 | なし |
| `waitMs` | 10000。Tendentia の `/api/trend-crawler/overview` を 1 回待つ。今の待ちの上限に合わせた。2000 へ縮める |

要求の項目は無い。

成功は `200 { available: true, openUrl, summary: { lastCrawledAt, crossHits: { title, sourceNames }[], genres: { genre, label, highlights: { title, url, sourceName, rank, reasons }[] }[] } }`。つながらない、設定が無い、相手が 2xx でないときも 200 で、`{ available: false, openUrl, reason }`。画面は `reason` をそのまま出す。

| 入力・状況 | 期待結果 |
|---|---|
| `TENDENTIA_URL` が無い | `available: false` |
| Tendentia が止まっている | `available: false` と理由 |
