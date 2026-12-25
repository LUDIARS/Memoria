# presence — 出席と、帰宅・出発の API

出席の知らせを受けて残す口と、自宅との位置の変化で知らせる決まりを扱う口。
帰宅と出発の仕組みは [feature/home-presence-notify.md](../feature/home-presence-notify.md)、位置の記録は [data/gps.md](../data/gps.md)、
自宅の印を付ける作業場所は [data/workplace.md](../data/workplace.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手)。`/api/home-presence` の下は、加えて [`鍵 admin`](common.md#来てよい相手) |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

## attendance.event.ingest

`POST /api/attendance/ingest`。単発、副作用あり。施設に着いた知らせを 1 件残す。使う相手は `legatus` (Aedilis の知らせの中継)。

| 項目 | 内容 |
|---|---|
| 認証と認可 | `同じ端末` に加えて、位置の受け口と同じ鍵。`X-Memoria-Ingest-Key`、`Authorization: Bearer`、`Basic` のパスワードのどれかで渡す。鍵は、設定に無ければ `LOCATIONS_INGEST_KEY` を使う。どちらにも無ければ、鍵を見ない |
| 相手の待ち | Legatus は 5 秒。送り直しはせず、失敗を Aedilis へ返す |
| 版 | 人、施設、時刻が同じものは一つ。送り直してよい |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `type` | 文字列 | 任意 | `attendance.checked_in` だけ。`null` か、省いても通る |
| `userId`、`facilityId` | 文字列 | 必須 | 空白だけは不可 |
| `checkedInAt` | 数 | 必須 | 0 より大きい、UNIX 時刻のミリ秒 |
| `reservationId` | 文字列か `null` | 任意 | 予約が無ければ `null` |
| `source` | 文字列 | 任意 | 50 字で切る。空か省くと `aedilis` |

ほかの項目 (名前など) は、来ても残さない。

| 応答 | 型 | 内容 |
|---|---|---|
| `ok` | 真偽 | `true` |
| `deduped` | 真偽 | 前に入れたものと同じなら `true` |
| `id` | 整数 | 入れた行の番号。`deduped` が `true` のときは意味を持たない |

| エラー | 条件 |
|---|---|
| `401 invalid ingest key` | 鍵が合わない。`www-authenticate` が付く |
| `400 invalid json` | 本文が JSON でない、`null`、`0`、空の文字列など |
| `400 unsupported type: …` | `type` が違う |
| `400 userId required` / `facilityId required` / `checkedInAt (epoch ms) required` | 無い、形が違う |

| 入力・状況 | 期待結果 |
|---|---|
| 同じ知らせを 2 回送る | どちらも 200。2 回目は `deduped: true` で、行は増えない |
| 鍵を決めてあり、鍵無しで送る | `401 invalid ingest key` |

## attendance.event.recent

`GET /api/attendance/recent`。単発、副作用なし。出席を、着いた時刻の新しい順に返す。鍵は要らない。
リポの中と、手元にあるほかのサービスの写しには、呼ぶ所が無い。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `facility` | 文字列 | 任意 | 施設の ID。省くと全部 |
| `limit` | 整数 | 任意 | 既定 50、1 から 500。数でなければ 400 |

応答は `items[]`。一件は `id`、`user_id`、`facility_id`、`checked_in_at` (ミリ秒)、`reservation_id`、`source`、`event_type`、
`ingested_at` (UTC の `YYYY-MM-DD HH:MM:SS`)。

## presence.home.read

`GET /api/home-presence`。単発、副作用なし。設定、知らせの決まり、今の状態を返す。使う相手は `browser`。

| 応答 | 型 | 内容 |
|---|---|---|
| `config` | オブジェクト | [設定の形](#設定の形) |
| `rules[]` | 配列 | [決まりの形](#決まりの形) |
| `status.home` | オブジェクトか `null` | `source` (`work_location` か `weather`)、`name`、`radiusM`。自宅が決まっていなければ `null`。緯度と経度は返さない |
| `status.zone` | 文字列か `null` | 最後に決めた区分。`home`、`near`、`away`。まだ決めていなければ `null` |
| `status.gpsAgeMin` | 数か `null` | 使える最後の位置が何分前か。誤差が 300 m を超える位置は数えない。無ければ `null` |
| `choices` | オブジェクト | 画面で選べるもの。`categories[]`、`channels[]`、出来事ごとの決まった文の `defaultMessages` |

## presence.home.update

`PUT /api/home-presence`。単発、副作用あり。設定と決まりを替える。使う相手は `browser`。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `config` | オブジェクト | 任意 | [設定の形](#設定の形)。省くと変えない |
| `rules` | 配列 | 任意 | [決まりの形](#決まりの形) の全部。省くと変えない |

- どちらも、来たほうを丸ごと置き換える。 `config` の中で省いた項目は既定に戻り、`enabled` を省くと切れる。
  `rules` に入れなかった決まりは消える。
- `rules` が配列でないか、`config` がオブジェクトでなければ、何も変えずに `400` で断る。
- 中の項目の形が違っても断らない。数は端に寄せ、読めない項目は既定にする。
- 切れていた見張りを入れると、前の区分を忘れて取り直す。入れた直後の 1 回目は知らせない。

応答は `ok: true` と、書いた後の `config` と `rules`。

| 入力・状況 | 期待結果 |
|---|---|
| `{"config":{"enabled":true,"nearRadiusM":100}}` | `nearRadiusM` は 300、ほかは既定。`rules` は変わらない |
| `{}` | 何も変わらない |

### 設定の形

| 項目 | 型 | 値域 | 既定 |
|---|---|---|---|
| `enabled` | 真偽 | - | `false` |
| `nearRadiusM` | 整数 | 300 から 5000。「近く」とみなす半径 | 1000 |
| `hysteresisM` | 整数 | 0 から 300。境目の余裕 | 50 |
| `staleMin` | 整数 | 1 から 120。これより古い位置では決めない (分) | 15 |
| `cooldownMin` | 整数 | 0 から 180。同じ出来事を次に知らせるまで (分) | 10 |

### 決まりの形

| 項目 | 型 | 値域と、読めないときの値 |
|---|---|---|
| `id` | 文字列 | 空か省くと、本体が UUID を付ける |
| `name` | 文字列 | 80 字まで。空なら `帰宅・出発通知` |
| `enabled` | 真偽 | `false` でなければ `true` |
| `event` | 文字列 | `approach` (近くに来た)、`arrive` (着いた)、`depart` (出た)。違えば `depart` |
| `message` | 文字列 | 200 字まで。空なら、出来事ごとの決まった文 |
| `includeTasks` | 真偽 | タスクの一覧を添えるか。`false` でなければ `true` |
| `filter` | オブジェクト | `categories[]` と `deadline`。`deadline` は `all` でなければ `due_today_or_overdue` |
| `sendWhenEmpty` | 真偽 | 当たるタスクが無くても送るか。`true` でなければ `false` |
| `destinations[]` | 配列 | `{ "kind": "line" }` か `{ "kind": "discord", "channel": … }`。知らない種類と重なりは除く。知らない `channel` は `announce` |

## presence.rule.test

決まりを一つ、今すぐ送る。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、書いた決まりが届くかを確かめる |
| 口 | `POST /api/home-presence/rules/{id}/test`。チェーン (運び方は未確定)。Actio、LINE、Discord を待つ |
| 使う相手 | `browser` |
| 副作用 | LINE か Discord に、本物の知らせが届く。決まりを切ってあっても、当たるタスクが無くても送る |
| `timeoutMs` | 160000。Actio の 15 秒を 2 回と、Discord の 120 秒に、組み立ての分を足した |
| `durable` | `true`。再起動の後は、送ったものを送り直さず `interrupted` で終える |
| 同時に進める数 | 同じ決まりは 1 つで、二つ目は[相乗り](common.md#相乗り)する |

要求は path の `id` だけ。本文は読まない。

```text
presence-test
├─ tasks                             タスクを選ぶ。includeTasks のときだけ
└─ sends        after tasks          送り先へ送る
   └─ destination × 送り先の数 (上限 8)   並列
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `tasks` | - | 必須 | `count:整数` | `actio-unavailable` (再試行可、`none`) | `actio` の `GET /api/tasks` を 2 回 | 1 秒、上限 30 秒 |
| `sends` | `tasks` があれば、それ | 必須 | `sent:整数` | `undelivered` (再試行可、`none`)。一つも届かないとき | 自分 | 子による |
| `destination` (`key` は `line` か `discord.<channel>`) | - | 任意 | なし。届いたかだけが要るため | `not-connected`、`refused` (再試行可、`none`)、`timeout` (再試行可、`unknown`) | LINE の API (上限 10 秒) か Discord の API | 1 秒、上限 120 秒 |

- 深さは 3、単位は最大 11。送り先の数は、LINE と Discord の 7 つのチャンネルで 8 が最大になる。
- Discord は、チャンネルの確認と送信の 2 回で、一回は 15 秒、失敗すると 3 回まで送り直す。
  今のコードは、混み合っていると言われると、言われた時間 (一回に 15 分まで) を待つ。チェーンでは 120 秒で打ち切る。

成功の `data` は `count` (添えたタスクの数) と `results[]` (`kind`、`ok`、`reason`)。根の失敗は `child-failed`。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_NOT_FOUND` | 0 | 決まりが無い | [presence.home.read](#presencehomeread) を読み直す |
| `MEMORIA_NOT_CONFIGURED` | 0 | 送り先が無い | 送り先を足す |

| 入力・状況 | 期待結果 |
|---|---|
| 送り先が 1 秒以内に答える | `succeeded` の応答一つ |
| Discord が遅い | 1 秒で `pending`。LINE の結果が先に届き、Discord が終わると終端が届く |
| LINE だけが失敗 | その `destination` は `failed`、根は `succeeded` |
| 一つも届かない | 根は `failed` |

| 切り替え | 内容 |
|---|---|
| 今の口 | 同じ path。送り終わるまで答えない。送り先は 1 つずつ順に送る。一つでも届けば 200、届かなければ 409 で、どちらも `ok`、`count`、`results[]`。送り先が無ければ 409、決まりが無ければ 404 で、`ok: false` と `reason`。Actio に届かなければ 500 |
| 今の相手 | 画面 (`ui/settings/home_screens.cpp`)。見張りが出来事を見つけたときの送信は、口を通らない |
| 変わること | 送り先ごとの結果が、終わった順に届く。Actio に届かないことが分かる |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |
