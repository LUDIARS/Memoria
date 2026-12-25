# visit — 閲覧の記録、位置、作業の記録の API

ブラウザで見たページ、端末から届いた位置、日ごとの作業の記録。仕組みは [feature/visit.md](../feature/visit.md)、[feature/gps.md](../feature/gps.md)、
[feature/uptime.md](../feature/uptime.md)、表は [data/visit.md](../data/visit.md) と [data/gps.md](../data/gps.md) にある。
位置を送る端末の設定は [setup/location-tracking.md](../setup/location-tracking.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | `/api/locations` で始まる口は [`同じ端末`](common.md#来てよい相手)。ほかは [`既知の端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

閲覧の時刻は UTC の `YYYY-MM-DD HH:MM:SS`、位置の時刻は UTC の ISO (`2026-01-02T03:04:05.000Z`) で返る。
`date` で一日を選ぶ口は、この PC の時間帯の日付で区切る。

## access.record

`POST /api/access`。単発、副作用あり。ブラウザで開いたページを記録する。初めて見るドメインなら、[分類](domain.md#状態)を裏で積む。

| 項目 | 内容 |
|---|---|
| 使う相手 | Chrome の拡張 (`extension/background.js`)。応答は読まず、失敗しても送り直さない |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `url` | 文字列 | 必須 | `http://` か `https://` で始まるもの。ほかは記録しない。長さの上限は無い |
| `title` | 文字列 | 任意 | 空なら、前の題名を残す |

応答は `matched` (ブックマークにあるか)、あれば `id`。記録しなかったときは `matched: false` と `ignored: true`。
同じページを重ねて送ると、その分だけ回数が増える。`url` が文字列でなければ `400 url required`。

| 入力・状況 | 期待結果 |
|---|---|
| ブックマークにあるページ | `matched: true`。ブックマークの開いた回数も増える |
| `chrome://` のページ | 200 で `ignored: true`。何も残らない |

ドメインの分類を止めるには、設定の `domain_catalog_auto_classify` を切る。

## visit.unsaved.list

`GET /api/visits/unsaved`。単発、副作用あり。今日見た、まだブックマークに無いページを、新しい順に全部返す。C++ の版から呼ぶ所は無い。

初めて見るページの情報を、裏で取りに行く。読むだけの口だが、外の取得と LLM の呼び出しが起きる。設定の `page_metadata_auto_fetch` を切ると起きない。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `since` | 文字列 | 任意 | UTC の `YYYY-MM-DD HH:MM:SS`。それ以後に見たものを返す。文字として比べるので、`T` の入った ISO の形だと、その日のものが抜ける |

応答は `items[]`。件数の上限は無い。

| 応答 | 型 | 内容 |
|---|---|---|
| `url`、`title`、`first_seen_at`、`last_seen_at`、`visit_count` | - | 見たページ。`title` は `null` になりうる |
| `domain` | 文字列か `null` | URL として読めなければ `null` |
| `catalog` | オブジェクトか `null` | [ドメインの辞書](domain.md#ドメインの形)の `site_name`、`description`、`can_do`、`kind`、`title`、`status` |
| `page` | オブジェクト | `status`、`summary`、`kind`、`meta_description`、`og_description`、`page_title`。まだ無ければ `status: "pending"` だけ、この端末のページは `skipped` だけ |

## visit.unsaved.count

`GET /api/visits/unsaved/count`。単発、副作用なし。今日見た、まだブックマークに無いページの数を `count` で返す。C++ の版から呼ぶ所は無い。

## visit.suggested.list

`GET /api/visits/suggested`。単発、副作用なし。まだブックマークに無いページを、保存していそうな順に全部返す。使う相手は MCP (`native/mcp/src/tools.cpp`)。

要求の query は `days` (任意、既定 30)。その日数より後に見たものを選ぶ。

応答は `items[]`。一件は `url`、`title`、`first_seen_at`、`last_seen_at`、`visit_count`、`domain`、`same_domain_bookmarks`、`same_path_prefix_bookmarks`、`score`。
`score` は、同じドメインのブックマーク 1 件につき 10、path の初めの区切りも同じなら 8、見た回数 1 回につき 2 (20 回まで) の合計。件数の上限は無い。

## visit.delete

`DELETE /api/visits`。単発、副作用あり。ページの記録を消す。一回ごとの記録 (`visit_events`) は残る。C++ の版から呼ぶ所は無い。

要求の本文は `urls` (文字列の配列、必須)。応答は `ok: true` と `removed`。`removed` は消えた数。
`urls` が配列でなければ `400 urls[] required`。

## visit.bookmark

URL をまとめてブックマークにする。

| 項目 | 内容 |
|---|---|
| 目的 | 画面と MCP が、見つけたページを保存する。[dig.sources.save](dig.md#digsourcessave) も同じ仕組みを使う |
| 口 | `POST /api/visits/bookmark`。[チェーン](chain.md) |
| 副作用 | ページを取って保存し、ブックマークを作る。保存したページの閲覧の記録を消す。自動の要約を切っていなければ、要約を裏で積む |
| 使う相手 | `browser` (`ui/ai/recommend_screens.cpp`)、MCP (`native/mcp/src/tools.cpp`)。どちらも 1 件ずつ送る |
| `timeoutMs` | 770000。5 件の束 (150 秒) を 2 つずつ、5 回動かす 750 秒に、保存の分を足した |
| `durable` | `true`。保存した分は残る |
| 同時に進める数 | 全体で 1 つずつ動かす。待ちは持たない。超えたら `CHAIN_BUSY` |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `urls` | 文字列の配列 | 必須 | 50 件まで。`http` と `https` だけを保存する |

```text
page-save
└─ save-batch   key=b1, b2, …     5 件ずつ取って保存する   並列
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `save-batch` × 5 件ごと (10 まで) | - | 任意 | `results:{url, status, id?, error?}[]` | `storage-failed` (再試行可、`partial`) | 対象のサイトと自分 (DB) | 数秒、上限 150 秒 |

- 深さは 2、単位は最大 11。一件の上限は 30 秒。
- 一件の失敗は束の失敗にせず、`results[]` の `status` で返す。要約の終わりは待たない。
- 束の結果は、届いた順に使ってよい。
- 取り消すと、残りは取りに行かない。保存した分は残る。

成功の `data` は、送った順に並べた `results[]`。`pending` の間は入れない。

| 応答 | 型 | 内容 |
|---|---|---|
| `url` | 文字列 | 送った値 |
| `status` | 文字列 | `queued` (保存した。要約はこれから)、`duplicate` (もうある)、`skipped` (URL でない)、`error` (取れなかった) |
| `id` | 数 | `queued` と `duplicate` のとき |
| `error` | 文字列 | `skipped` と `error` のとき |

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `urls` が配列でない、50 件を超えた | 要求を直す |
| `CHAIN_BUSY` | 1 | ほかの保存が動いている | 時間を置いて、同じ要求を出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| もうあるページだけ | `succeeded` の応答一つ。全部 `duplicate` |
| 12 件 | 1 秒で `pending`。束が 3 つできて、終わった順に push が届く |
| 1 件だけ 404 | 根は `succeeded`。その件は `status: error` |

| 切り替え | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、全部を順に取り終わるまで答えない。`{ "results": [...] }`。配列でなければ `400 urls[] required`、50 件を超えたら `400 urls must be 50 or fewer` |
| 今の相手 | 画面と MCP。MCP は 120 秒まで待つ |
| 変わったこと | チェーンでは、1 秒で返り、保存した分から届く。並列になる |
| 並べて動かす間 | 画面と MCP が新しい口に替わるまで今の応答を残す |

## worklog.browsing.read

`GET /api/worklog/browsing`。単発、副作用なし。その日に最後に見たページを、新しい順に返す。使う相手は `browser` と `genius`。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `date` | 文字列 | 必須 | `YYYY-MM-DD` |
| `visit_limit` | 数 | 任意 | 1〜2000、既定 200 |
| `revisit_limit` | 数 | 任意 | 1〜500、既定 100 |
| `domain_limit` | 数 | 任意 | 1〜200、既定 30 |

| 応答 | 型 | 内容 |
|---|---|---|
| `date` | 文字列 | 選んだ日 |
| `visits[]` | 配列 | `url`、`title`、`first_seen_at`、`last_seen_at`、`visit_count`、`is_bookmarked` (0 か 1)、`bookmark_id`、`bookmark_title`、`domain`、`catalog` (`site_name`、`kind`、`description`、`status` か `null`) |
| `revisits[]` | 配列 | ブックマークのうち、その日に最後に開いたもの。`id`、`url`、`title`、`summary`、`visit_count`、`last_seen_at`、`first_seen_at` |
| `top_domains[]` | 配列 | `domain`、`pages`、`visits`、`catalog_status` (辞書に無ければ `null`) |
| `total_pages`、`total_visits` | 数 | 上限で切る前の合計 |

ページは一つの日にだけ出る。昨日見たページを今日また見ると、昨日の一覧からは消える。`visit_count` と `visits` は、その日の回数でなく、初めて見てからの合計になる。

`date` が無いか形が違えば `400 invalid date`。

| 入力・状況 | 期待結果 |
|---|---|
| 昨日 3 回、今日 1 回見たページ | 今日の一覧に `visit_count: 4` で出る。昨日の一覧には出ない |

## worklog.server.read

`GET /api/worklog/server-events`。単発、副作用なし。その日に始まったか終わった、Memoria の起動と停止を、時刻の順に返す。使う相手は `browser` と `genius`。

要求の query は `date` (`YYYY-MM-DD`、必須)。応答は `date` と `items[]`。`date` が無いか形が違えば `400 invalid date`。

一件は `id`、`type`、`occurred_at`、`ended_at`、`duration_ms`、`details_json`、それを読んだ `details`。`type` は `start`、`stop`、`restart`
(止まっていたのが 5 分まで)、`downtime` (5 分より長い)。`ended_at` と `duration_ms` は、`restart` と `downtime` のほかは `null`。

日付を選ばない `/api/events` と、今の生存の印の `/api/uptime` は [misc.md](misc.md) にある。

## 位置の決まり

- `tracks_enabled` を切ると、記録を変える口 ([受ける](#locationingest)、[消す](#locationdelete)、[名前を調べる](#locationplaceresolve)、[まとめる](#locationcompress)) は `403 tracks are disabled` になる。
- `tracks_visible` を切ると、読む口は 200 のまま、空の結果を返す。
- 同じ所に止まっている間の点は、始めの点と終わりの点の 2 行にまとめる。3 点が互いに 50 m より近い間だけ、終わりの行を新しい点で書き替え、代表する数を `samples_count` に足す。
- 位置は、この口のほかに、内蔵の MQTT の受け口と、この PC の WiFi からも入る。どれも同じ表に書く。

一点の形は次のとおり。無い値は `null`。

| 項目 | 型 | 内容 |
|---|---|---|
| `id` | 数 | 行の番号 |
| `user_id`、`device_id` | 文字列 | 端末の持ち主 (既定 `me`) と、端末の名前 |
| `recorded_at` | 文字列 | 端末が測った時刻 |
| `lat`、`lon` | 数 | 緯度と経度 (度) |
| `accuracy_m`、`altitude_m`、`velocity_kmh`、`course_deg` | 数 | 誤差、高さ、時速、向き |
| `place_name`、`place_address`、`place_source` | 文字列 | 場所の名前、住所、出どころ (`places`、`geocode`、`cached`、`failed`)。まだ調べていなければ `place_source` が `null` |

## location.ingest

`POST /api/locations/ingest`。単発、副作用あり。端末から位置を 1 点受ける。場所の名前を裏で調べ、開いている画面へ [push](#locationlivesubscribe) を送る。

| 項目 | 内容 |
|---|---|
| 認証と認可 | [`同じ端末`](common.md#来てよい相手)。加えて、[鍵](#locationkeyissue)を作ってあれば、`X-Memoria-Ingest-Key`、`Authorization: Bearer`、`Authorization: Basic` (名前は問わず、パスワードが鍵) のどれか |
| 使う相手 | OwnTracks の HTTP モード |

別の端末からは、公開用の名前とこの PC の中の中継を通って届いたものだけを受ける。Tailscale の番地へ直接送ると 403 になる。Tailscale では MQTT を使う。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `lat`、`lon` | 数 | 必須 | ±90 と ±180 まで。数に読める文字列も受ける |
| `recorded_at` か `tst` | 文字列か数 | 任意 | `recorded_at` は時刻で、UTC の ISO に直して書く。`tst` は epoch の秒。読めなければ `400 recorded_at / tst must be a time`。どちらも無ければ今 |
| `device_id` か `tid`、または `X-Limit-D` の見出し | 文字列 | 任意 | 端末の名前 |
| `user_id` | 文字列 | 任意 | 既定 `me`。ほかの値の点は、一覧と日ごとの口に出ない |
| `accuracy_m` か `acc`、`altitude_m` か `alt`、`velocity_kmh` か `vel`、`course_deg` か `cog`、`battery_pct` か `batt` | 数 | 任意 | 文字列で書いた数は読まない |
| `conn` | 文字列 | 任意 | 回線の種類 |

応答の本文は空の配列。`x-memoria-insert-id` の見出しに行の番号、`x-memoria-insert-skipped` に、同じ点がもうあったか (`true` か `false`) を入れる。

| エラー | 条件 |
|---|---|
| `401 invalid ingest key` | 鍵が違う。`WWW-Authenticate` が付く |
| `400 json body required` | JSON のオブジェクトでない |
| `400 lat / lon required (number)` / `lat / lon out of range` | 緯度と経度が無い、範囲の外 |

同じ端末の同じ時刻の点は一つになる。ただし、まとめられて消えた時刻の点を送り直すと、重なりと分からず、終わりの行の時刻が戻る。

| 入力・状況 | 期待結果 |
|---|---|
| 最後の点と同じ時刻の点をもう一度送る | 200、`x-memoria-insert-skipped: true` |
| 止まったまま 10 点送る | 行は 2 つ。終わりの行の `samples_count` は 9 |
| 鍵を作っていない | この端末からなら、鍵が無くても受ける |

## location.list

`GET /api/locations`。単発、副作用なし。期間か一日の点を、時刻の順に全部返す。件数の上限は無い。使う相手は `browser` と `genius`。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `date` | 文字列 | 任意 | `YYYY-MM-DD`。あれば、下の 3 つは見ない |
| `from`、`to` | 文字列 | 任意 | UTC の ISO。両端を含む。文字として比べる |
| `device` | 文字列 | 任意 | 端末の名前。完全一致 |

`date` を渡したときの応答は `date`、`points[]`、`transit_rides[]` (その日の乗車)。`points[]` は `user_id` を除く[一点の形](#位置の決まり)と、`samples_count`、`samples_first_at`。
渡さないときの応答は、渡した `from` と `to`、`deviceId`、`points[]`。`points[]` に場所の名前は入らず、`battery_pct` と `conn` が入る。

| エラー | 条件 |
|---|---|
| `400 date must be YYYY-MM-DD` | `date` の形が違う |

`transit_rides[]` の日は、書いてある出発の時刻の字面で選ぶ。GPS から見つけた乗車は UTC で書いてあるので、日本時間の朝 9 時より前の乗車は、前の日に入る。

## location.recent.list

`GET /api/locations/recent`。単発、副作用なし。届いた点を、新しく届いた順に返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit` | 数 | 任意 | 1〜500、既定 50。数に読めないと `500` (文字) になる |
| `decimate` | 数 | 任意 | この距離 (m) より近い点を間引く。既定は設定の値 |
| `device` | 文字列 | 任意 | 端末の名前 |

応答は `points[]` ([一点の形](#位置の決まり)と、届いたままの `raw_json`)、使った間引きの `decimated`、読んだ数の `pool`。

## location.latest.read

`GET /api/locations/latest`。単発、副作用なし。測った時刻の最も新しい点を `point` で返す。点が無ければ `null`。持ち主は区別しない。

## location.day.list

`GET /api/locations/days`。単発、副作用なし。点のある日を、新しい順に返す。使う相手は `browser` と `genius`。

要求の query は `limit` (任意、既定 365、最大 3650)。応答は `days[]` (`day`、`points`、`first_at`、`last_at`)。時刻の読めない点があれば、`day` が `null` の行が入る。

## location.delete

`DELETE /api/locations`。単発、副作用あり。ある時刻より前の点を消す。認証は [location.ingest](#locationingest) と同じ。C++ の版から呼ぶ所は無い。

要求の query は `older_than` (UTC の ISO、必須)。応答は消した数の `removed`。無いか空なら `400 older_than (ISO) required`。

時刻として読めない値 (`today` など) も、同じ `400` で断る。時差の付いた時刻は UTC に直して比べる。

| 入力・状況 | 期待結果 |
|---|---|
| `older_than=2026-01-01T00:00:00.000Z` | それより前の点だけが消える |

## location.place.resolve

まだ場所の名前を調べていない点を、まとめて調べる。C++ の版から呼ぶ所は無い。

| 項目 | 内容 |
|---|---|
| 目的 | 利用者が、地図の鍵を入れた後などに、残った点の名前を調べ直す |
| 口 | `POST /api/locations/resolve-all`。チェーン |
| 副作用 | 点の場所の名前を書く。緯度と経度を Google の地図へ送る |
| `timeoutMs` | 5600000。500 点を、一点 11 秒 (問い合わせ 5 秒 × 2 と間の 1 秒) で順に調べる 5500 秒に、読み書きの分を足した |
| `durable` | `true`。調べた分は残る |
| 同時に進める数 | 全体で 1 つ。二つ目は[相乗り](common.md#相乗り)する |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit` | 数 | 任意 | 1〜500、既定 100 |
| `step_ms` | 数 | 任意 | 一点ごとに空ける時間。既定 150。1000 まで |
| `reset` | 真偽か 1 | 任意 | `true` なら、前に失敗した点も調べ直す |

```text
place-names
├─ pick                                   調べる点を選ぶ
└─ points        after pick               束をまとめるだけ
   ├─ point-batch   key=b1                50 点ずつ調べる
   ├─ point-batch   key=b2   after b1
   └─ …                                   10 束まで
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `pick` | - | 必須 | `points:整数, reset:整数` | `storage-failed` (再試行可、`none`)、`already-running` (再試行可、`partial`) | 自分 (DB) | 1 秒、上限 5 秒 |
| `points` | `pick` | 必須 | なし。子をまとめるだけ | `unit-limit` | 自分 | 子による |
| `point-batch` × 50 点ごと (10 まで) | 前の束 | 任意 | `ok:整数, failed:整数` | `storage-failed` (再試行可、`partial`) | Google の地図 | 上限 550 秒 |

- 深さは 3、単位は最大 13。束は順に進める。近い点は、先に調べた点の名前を使い回すため。
- 一点の失敗は束の失敗にせず、`failed` に数える。その点は `place_source` が `failed` になり、`reset` を付けるまで調べ直さない。
- 成功の `data` は `processed`、`ok`、`failed`、`reset`。`pending` の間は入れない。
- 拒否は `MEMORIA_FORBIDDEN` (`retryable` 0、`tracks_enabled` を切ってある) だけ。

| 入力・状況 | 期待結果 |
|---|---|
| 調べる点が無い | `succeeded` の応答一つ。`processed` は 0 |
| 120 点ある (`limit` 500) | 1 秒で `pending`。束が 3 つ、順に終わって push が届く |
| 地図の鍵が無い | 根は `succeeded`。全部の点が `failed` に数えられる |

| 切り替え | 内容 |
|---|---|
| 今の口 | 同じ path。全部を調べ終わるまで答えない。`processed`、`ok`、`failed`、`reset` |
| 今の相手 | 見つからない |
| 変わること | 1 秒で返り、束ごとに進み具合が届く。二重に頼んでも、同じ点を二度調べない |
| 並べて動かす間 | 呼ぶ所が無いので、すぐ替えてよい |

## location.place.errors

`GET /api/locations/resolve-debug`。単発、副作用なし。場所の名前を調べられなかった理由を、新しい順に 20 件まで返す。C++ の版から呼ぶ所は無い。

応答は `recent_errors[]`。一件は `ts` (epoch の秒)、`api` と、その失敗の項目。鍵は伏せる。本体の中だけにあり、再起動で消える。

## location.compress

`POST /api/locations/compress`。単発、副作用あり。貯まった点のうち、止まっている間の点を 2 行にまとめ直す。C++ の版から呼ぶ所は無い。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `device_id` | 文字列 | 任意 | 省くと全部の端末 |
| `threshold` | 数 | 任意 | 止まっているとみなす距離 (m)。0 より大きい数。既定 50 |

応答は `devices[]` (`device_id`、`before`、`after`、`deleted`、`segments`)、`total_deleted`、`total_segments`、`total_kept`。
重ねて頼んでも、二度目は何も消えない。消した点は戻せない。全部の点を読む間、DB を使うほかの口は待つ。

## location.key.read

`GET /api/locations/settings`。単発、副作用なし。応答は `has_key`、初めと終わりの 4 文字だけの `key_preview`、`source` (`settings`、`env`、`none`)。

## location.key.issue

`POST /api/locations/settings/regenerate`。単発、副作用あり。[location.ingest](#locationingest) と出席の受け口が使う鍵を作る。前の鍵は使えなくなる。

応答は `key` と `key_preview`。全体を返すのはこの応答だけ。

## location.key.delete

`DELETE /api/locations/settings/key`。単発、副作用あり。画面で作った鍵を消す。応答は `{ "ok": true }`。
環境変数 `LOCATIONS_INGEST_KEY` があれば、その鍵が効く。どちらも無ければ、位置の口は鍵なしで受ける。

## location.live.subscribe

`WebSocket /ws/locations`。副作用なし。届いた位置と、分かった場所の名前を、開いている画面へ送る。

| 項目 | 内容 |
|---|---|
| 認証と認可 | [`既知の端末`](common.md#来てよい相手) |
| 使う相手 | `browser` (`ui/assets/tracks.js`)。切れたら 3 秒後につなぎ直し、その日の点を読み直す |
| 向き | 位置はサーバから画面だけ。[チェーンの続き](chain.md#chainpush)が相乗りするので、画面からは `chain.` で始まるものだけを読む。1 通 4 KiB まで |
| 保つ仕組み | サーバが 30 秒ごとに ping を送る。送りきれない分が 16 MiB 溜まった相手は切る |

| `type` | 項目 | いつ |
|---|---|---|
| `hello` | `ts` (epoch のミリ秒) | つないだとき |
| `location` | `point` ([一点の形](#位置の決まり)から場所の名前を除いたもの) | 点を足したか、終わりの行を書き替えたとき。同じ `id` が何度も来る |
| `location.resolved` | `id`、`place_name`、`place_address`、`place_source` | 場所の名前を調べ終わったとき。`cached` で名前が `null` のときは、もう名前がある点 |

切れている間の分は送り直さない。つなぎ直したら [location.list](#locationlist) で読む。`tracks_visible` を切っていても送る。

## C++ の版に無い口

| 口 | 扱い |
|---|---|
| `POST /api/visits/external`、`GET /api/visits/external/stats` | 移さない。Legatus の DNS / SNI の記録で、K.M. が消すと決めた ([計画](../plan/cpp-port.md) の 7 章)。前に届いた分の数は `GET /api/external/stats` の `dns` で読める |
| `POST /api/legatus/location-summary` | 移さない。同上。位置は MQTT か [location.ingest](#locationingest) で受ける |

前のこの文書にあった次の口は、TS の版にも C++ の版にも無い。

| 口 | 置き換え |
|---|---|
| `GET /api/visits` | [visit.unsaved.list](#visitunsavedlist) |
| `POST /api/visits/save` | [visit.bookmark](#visitbookmark) |
| `GET /api/locations/unresolved` | [location.recent.list](#locationrecentlist) の `place_source` |
| `POST /api/locations/settings/clear` | [location.key.delete](#locationkeydelete) |
| `GET /api/page-metadata`、`POST /api/page-metadata/refresh` | [visit.unsaved.list](#visitunsavedlist) の `page` |
| `GET /api/worklog/activity` | [activity.md](activity.md) の `GET /api/activity/events` |
