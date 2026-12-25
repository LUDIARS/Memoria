# 支出ログ API

Quaestor から支出の記録を写し、日記や滞在の記録と合わせて見せる。正本は `native/server/src/spending_log/`。値は本人のお金の記録なので、応答は控えに残さず (`Cache-Control: no-store`)、ログにも書かない。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末`。loopback のほか、同じ端末の中継 (Access) は Host と Origin が合うときだけ通す。LAN の端末は断る |
| 使う相手 | `browser` (画面 `/ui/worklog/spending`) |
| `waitMs` | 1000 |

## 共通の項目

- `privacy_class` と `retention_scope`: この記録の扱いの印。応答に必ず入る。
- `llm_relay_scope`: LLM に渡してよい範囲。`diary_only` か `diary_and_spending_advice`。本人の同意 (`spending.advice-settings.edit`) で決まる。
- 複数の通貨は合算せず、通貨ごとに並べる。地図のリンクは `http` と `https` だけを受け付ける。

## spending.sync

| 項目 | 内容 |
|---|---|
| 目的 | Quaestor から、期間の記録を写し直す |
| 口 | `POST /api/spending-logs/sync` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | その期間の記録を Quaestor の中身で置き換える。Quaestor で消したものは消える |
| `timeoutMs` | 30000。Quaestor の 15 秒と、書き込みの 10 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true`。置き換えは 1 回の取引で行い、途中の形は残らない |
| `cancel` | `cooperative`。書き始めたら止めない |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `date_from`、`date_to` | `YYYY-MM-DD` | 任意 | 省くと、端末の日付で直近 30 日。最大 366 日 |

### チェーンの形

```text
spending-sync
├─ export                    Quaestor から受け取る
└─ replace   after export    期間を置き換える
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `export` | - | 必須 | `records:整数` | `quaestor-unavailable` (届かない、断られた、形が違う。再試行可)、`range-mismatch` (再試行不可) | 自分から `quaestor` の `GET /v1/integrations/memoria/spending-logs` | 1 秒、上限 15 秒 |
| `replace` | `export` | 必須 | `inserted_or_updated:整数, removed:整数` | `storage-failed` (再試行可)。何も変わらない | 自分 | 0.1 秒、上限 10 秒 |

- 深さは 2。単位の数は 3。
- 接続先は Excubitor の渡す `QUAESTOR_URL` だけを使い、loopback でなければ断る。よそへの転送も追わない。
- 同じ期間を 2 回写しても、結果は同じ。

### 応答とエラー

成功の `data` は、今の応答から `daily_summaries` を除いたもの。日ごとのまとめは [`spending.record.list`](#spendingrecordlist) で読む。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid JSON body` | 0 | 読めない本文 | 直す |
| 400 (場所と理由の文) | 0 | 日付や項目の形が違う | 直す |
| 400 `date_from must be on or before date_to`、`date range must not exceed 366 days` | 0 | 期間が違う | 直す |
| 503 `QUAESTOR_URL is not configured by Excubitor` | 0 | 接続先が無い | Excubitor の設定を直す |
| 502 `Quaestor returned a different date range`、`Quaestor spending-log export failed (…)` | 1 | Quaestor の失敗 | Quaestor を確かめる |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |
| `CHAIN_BUSY` | 1 | 同期の途中 | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 1 秒以内に終わる | `succeeded` の応答一つ |
| Quaestor が 5 秒かかる | 1 秒で `pending`、残りは push |
| Quaestor が止まっている | `export` と根が `failed`、`replace` は `skipped`。前の記録は残る |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 終わるまで最大 15 秒と書き込みの間、答えない。`200 { ok, privacy_class, retention_scope, llm_relay_scope, date_from, date_to, inserted_or_updated, removed, daily_summaries }` |
| 今の相手 | `/ui/worklog/spending/fetch` |
| 変わること | 1 秒で答え、どちらで止まったかが分かる |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## spending.record.list

| 項目 | 内容 |
|---|---|
| 目的 | 写した記録と、日ごとの合計を見る |
| 口 | `GET /api/spending-logs` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `date_from`、`date_to` | `YYYY-MM-DD` | 任意 | 省くと全部の期間 |
| `source_kind` | 文字列 | 任意 | `receipt` (レシート)、`transaction` (カードや銀行の明細)。省くと両方 |

成功は `200 { privacy_class, retention_scope, llm_relay_scope, records, count, daily_summaries }`。`daily_summaries[]` は、その日の通貨ごとの合計 (`total_amount`) と、場所ごとの合計 (`places`)。期間を省くと全部を返すので、画面は必ず期間を付ける。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 (場所と理由の文) | 0 | 日付や項目の形が違う | 直す |
| 400 `date_from must be on or before date_to`、`date range must not exceed 366 days` | 0 | 期間が違う | 直す |

| 入力・状況 | 期待結果 |
|---|---|
| `source_kind=receipt` | レシートだけ |

## spending.stay.read

| 項目 | 内容 |
|---|---|
| 目的 | 支出を、位置の記録と突き合わせる |
| 口 | `GET /api/spending-logs/stays` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `date_from`、`date_to` | `YYYY-MM-DD` | 任意 | 省くと、端末の日付で直近 30 日。最大 366 日 |
| `currency` | 3〜8 文字 | 任意 | 今は使わない |

成功は `200 { privacy_class, retention_scope, date_from, date_to, days, count }`。結果は残さない。対象は本人の位置の記録だけで、時刻の無いレシートの日付は、端末の日付で決める。`nearest_gps` は時刻と場所の名前だけを返し、照合に使った座標や住所は返さない。

`days[].entries[].status`:

- `confirmed_by_gps`: 同じ時刻の位置が 300 m 以内にある
- `time_matched`: 時刻は合うが、座標では確かめられない (支出に座標が無い場合を含む)
- `conflict`: 同じ時刻の位置が 2 km 以上離れている (通販や、後日の計上かもしれない)
- `no_gps`: 前後 30 分に位置が無い

`enriched_place_name` は、位置の側に場所の名前が無く、支出の店の名前で補えるときだけ入る。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 (場所と理由の文) | 0 | 日付や項目の形が違う | 直す |
| 400 `date_from must be on or before date_to`、`date range must not exceed 366 days` | 0 | 期間が違う | 直す |

| 入力・状況 | 期待結果 |
|---|---|
| 通販の支出 | `conflict` か `no_gps` |

## spending.analytics.read

| 項目 | 内容 |
|---|---|
| 目的 | 支出の傾向を、LLM を使わずに集計する |
| 口 | `GET /api/spending-logs/analytics` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `date_from`、`date_to` | `YYYY-MM-DD` | 任意 | 省くと、端末の日付で直近 30 日。最大 366 日 |
| `currency` | 3〜8 文字 | 任意 | 省くと、件数の一番多い通貨 |

成功は `200 { privacy_class, retention_scope, currencies, analytics }`。同意が無くても使える。`analytics` には次が入る。

- 合計と 1 日の平均
- 入力の元、分類、支払いの手段、店、曜日ごとの合計
- 月ごとの推移と、前の月との比
- 定期の課金の候補 (同じ店と金額が 2 か月以上)
- 飛び抜けた支出 (分類の中央値の 3 倍以上)
- 予定の支出と、想定の外の支出

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 (場所と理由の文) | 0 | 日付や項目の形が違う | 直す |
| 400 `date_from must be on or before date_to`、`date range must not exceed 366 days` | 0 | 期間が違う | 直す |

| 入力・状況 | 期待結果 |
|---|---|
| 記録が無い | `currencies: []`、合計 0 |

## spending.advice-settings.read

| 項目 | 内容 |
|---|---|
| 目的 | 助言の同意と、使うローカルの LLM を読む |
| 口 | `GET /api/spending-logs/advice/settings` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { settings: { consent, base_url, model } }`。既定は false、`http://127.0.0.1:11434/v1`、`gemma4:12b`。

| 入力・状況 | 期待結果 |
|---|---|
| 何も設定していない | `consent: false` |

## spending.advice-settings.edit

| 項目 | 内容 |
|---|---|
| 目的 | 助言の同意と、使うローカルの LLM を変える |
| 口 | `PUT /api/spending-logs/advice/settings` |
| 副作用 | 設定を変える。`consent` を変えると、写した記録の `llm_relay_scope` もすぐ変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `consent` | 真偽 | 任意 |  |
| `base_url` | 文字列 | 任意 | loopback の http(s) の URL だけ |
| `model` | 文字列 | 任意 | 1 文字以上 |

成功は `200 { ok: true, settings, relay_scope_updated }`。`relay_scope_updated` は、範囲を変えた記録の数。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid JSON body` | 0 | 読めない本文 | 直す |
| 400 (理由の文) | 0 | 形が違う、または loopback でない URL | 直す |

| 入力・状況 | 期待結果 |
|---|---|
| 外の URL | 400。何も変わらない |
| `{ consent: false }` | 全部の記録が `diary_only` になる |

## spending.advice.list

| 項目 | 内容 |
|---|---|
| 目的 | 作った助言を一覧する |
| 口 | `GET /api/spending-logs/advice` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { settings, reports }`。新しい順に 20 件。`reports[]` は `id, date_from, date_to, currency, provider_label, model, analytics, advice_markdown, record_count, generated_at`。

| 入力・状況 | 期待結果 |
|---|---|
| 一度も作っていない | `reports: []` |

## spending.advice.make

| 項目 | 内容 |
|---|---|
| 目的 | 支出の傾向から、助言を一つ作る |
| 口 | `POST /api/spending-logs/advice` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 助言を 1 件残す。集計の結果だけを、この端末の LLM に渡す |
| `timeoutMs` | 190000。LLM の 180 秒と、集計の余裕 |
| `retainMs` | 3600000 |
| `durable` | `true`。できた助言は残る |
| `cancel` | `cooperative` |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `date_from`、`date_to` | `YYYY-MM-DD` | 任意 | 省くと、端末の日付で直近 30 日。最大 366 日 |
| `currency` | 3〜8 文字 | 任意 | 省くと、件数の一番多い通貨 |

### チェーンの形

```text
spending-advice
├─ analyze                   集計する
└─ compose   after analyze   助言を書いて残す
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `analyze` | - | 必須 | `record_count:整数, currency:文字列` | `no-consent`、`no-records` (どちらも再試行不可) | 自分 | 0.1 秒、上限 5 秒 |
| `compose` | `analyze` | 必須 | なし。助言は `spending.advice.list` で読む | `llm-failed` (届かない、時間切れも。再試行可) | 自分から、この端末の LLM (`base_url`) | 60 秒、上限 180 秒 |

- 深さは 2。単位の数は 3。
- LLM に渡すのは集計の結果だけで、品の名前と座標は渡さない。店と支払いの手段の名前は引用として符号化し、その中の命令には従わせない。
- loopback からよそへの転送は追わない。

### 応答とエラー

成功の `data` は `report`。`spending.advice.list` の 1 件から `analytics` と `advice_markdown` を除いた形。この 2 つは金額や店の名前を含むので、チェーンの記録に残さない。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid JSON body` | 0 | 読めない本文 | 直す |
| 400 (場所と理由の文) | 0 | 日付や項目の形が違う | 直す |
| 400 `date_from must be on or before date_to`、`date range must not exceed 366 days` | 0 | 期間が違う | 直す |
| 403 (同意が無いという文) | 0 | `consent` が false | 設定で同意してから出し直す |
| 502 (理由の文) | 1 | LLM に届かない、モデルが無い | LLM を起動して出し直す |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |
| `CHAIN_BUSY` | 1 | 前の助言を作っている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 同意が無い | `analyze` が `no-consent` で `failed`。LLM は呼ばない |
| 60 秒かかる | 1 秒で `pending`。集計が見える |
| LLM が起動していない | `compose` と根が `failed` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 終わるまで最大 180 秒答えない。`200 { ok, report }`。失敗は、同意が無ければ 403、LLM の失敗は 502 |
| 今の相手 | `/ui/worklog/spending` |
| 変わること | 1 秒で集計が見え、書き終わりは push で届く |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |
