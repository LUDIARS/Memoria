# furusato — ふるさと納税

控除の上限の見積もり、返礼品の記録、気になる品、LLM の提案。path は全部 `/plugins/furusato-nozei` で始まる。正本は `native/server/src/furusato/`。
失敗の形は `{ ok: false, error }` で、ほかの口と違う。本文が JSON の `null` のときは、どの口も 500 になる (読めない本文は空のオブジェクトとして扱う)。400 で断るように直す。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/userapps/furusato`) |
| `waitMs` | 1000 |

## 行の形

- `Gift`: `id, year, municipality, product_name, category, amount_yen, donated_at, expected_ship_start, expected_ship_end, arrived_at, notified_at, reminded_at, source_url, image_url, memo, created_at, updated_at`。日付は `YYYY-MM-DD` の文字列として扱い、形は確かめない。
- `GiftBookmark`: `id, site, municipality, product_name, amount_yen, url, image_url, category, memo, status, converted_gift_id, created_at`。`status` は `watching`、`donated`、`dismissed`。

## furusato.page.open

| 項目 | 内容 |
|---|---|
| 目的 | 前の番地のしおりから、今の画面へ送る |
| 口 | `GET /plugins/furusato-nozei`、`GET /plugins/furusato-nozei/` |
| 副作用 | なし |

要求の項目は無い。

`303` で `/ui/userapps/furusato` へ送る。

| 入力・状況 | 期待結果 |
|---|---|
| どちらの path でも | 同じ画面が開く |

## furusato.settings.read

| 項目 | 内容 |
|---|---|
| 目的 | 控除の上限を見積もるための設定と、その見積もりを読む |
| 口 | `GET /plugins/furusato-nozei/api/settings` |
| 副作用 | なし。ただし、初めて読むときに既定の行を作る |

要求の項目は無い。

成功は `200 { settings, limit }`。

- `settings`: `annual_income_yen, marital_status, dependents_general, dependents_specific, social_insurance_rate, other_deductions_yen, updated_at`
- `limit`: `limitYen, employmentIncomeYen, incomeTaxRatePercent, residentTaxIncomeLevyYen, note`。おおよその計算なので、`note` を必ず一緒に見せる。

| 入力・状況 | 期待結果 |
|---|---|
| 初めて読む | 収入 0、上限 0 の既定 |

## furusato.settings.save

| 項目 | 内容 |
|---|---|
| 目的 | 設定を残す |
| 口 | `POST /plugins/furusato-nozei/api/settings` |
| 副作用 | `plugin_furusato_nozei_settings` の 1 行を書き換える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `annual_income_yen`、`dependents_general`、`dependents_specific`、`other_deductions_yen` | 数 | 任意 | 四捨五入して、0 未満は 0 |
| `marital_status` | 文字列 | 任意 | `single`、`spouse_deduction` |
| `social_insurance_rate` | 数 | 任意 | 0〜0.3 に寄せる |

成功は `200` で、`furusato.settings.read` と同じ形。形の合わない項目は無視する。

| 入力・状況 | 期待結果 |
|---|---|
| 一部だけ送る | ほかの項目は変わらない |

## furusato.limit.simulate

| 項目 | 内容 |
|---|---|
| 目的 | 設定を残さずに、上限だけを見積もる |
| 口 | `POST /plugins/furusato-nozei/api/simulate` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `annual_income_yen`、`dependents_general`、`dependents_specific`、`other_deductions_yen` | 数 | 任意 | 四捨五入して、0 未満は 0 |
| `marital_status` | 文字列 | 任意 | `single`、`spouse_deduction` |
| `social_insurance_rate` | 数 | 任意 | 0〜0.3 に寄せる |

成功は `200 { limit }`。送らない項目は、残した設定を使う。

| 入力・状況 | 期待結果 |
|---|---|
| 収入だけ変えて送る | `limit` が変わり、設定は変わらない |

## furusato.summary.read

| 項目 | 内容 |
|---|---|
| 目的 | その年の寄付の合計と、残りの枠を読む |
| 口 | `GET /plugins/furusato-nozei/api/summary` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `year` | 数 | 任意 | 既定は今年 |

成功は `200 { year, totalDonatedYen, limitYen, remainingYen, years }`。`years` は返礼品のある年を新しい順に並べたもの。`limitYen` は、過ぎた年でも今の設定で計算する。

| 入力・状況 | 期待結果 |
|---|---|
| 上限より多く寄付した | `remainingYen` は 0 |

## furusato.suggestion.make

| 項目 | 内容 |
|---|---|
| 目的 | 残りの枠の使い方を LLM に提案させる |
| 口 | `POST /plugins/furusato-nozei/api/suggest` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 提案を 1 行足す |
| `timeoutMs` | 190000。LLM の 180 秒に、読み書きの 10 秒を足した |
| `retainMs` | 3600000 |
| `durable` | `true`。できた提案は残る。途中で止まったら `interrupted` |
| `cancel` | `cooperative` |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `year` | 数 | 任意 | 既定は今年 |

### チェーンの形

```text
furusato-suggest
├─ material                  枠と、返礼品と、気になる品を集める
└─ compose   after material  提案を書いて残す
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `material` | - | 必須 | `limitYen, donatedYen, gifts:整数, bookmarks:整数` | `storage-failed` (再試行可) | 自分 | 0.05 秒、上限 5 秒 |
| `compose` | `material` | 必須 | なし。提案は `data` にある | `llm-failed` (時間切れも)、`empty-answer` (どちらも再試行可) | 自分から LLM (`plugin_llm`) | 20 秒、上限 180 秒 |

- 深さは 2。単位の数は 3。
- LLM に渡すのは、品と気になる品をそれぞれ 40 件までと、上限と合計の金額。
- `compose` の結果は案で、寄付や記録はしない。

### 応答とエラー

成功の `data` は `suggestion:{ id, year, body_md, created_at }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `CHAIN_BUSY` | 1 | 前の提案を作っている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| LLM が 1 秒以内に答える | `succeeded` の応答一つ |
| 20 秒かかる | 1 秒で `pending`。`material` の結果が入っている。提案は push で届く |
| LLM が使えない | `compose` と根が `failed`。提案は残らない |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | LLM が終わるまで最大 180 秒答えない。`200 { ok: true, suggestion }`、失敗は `502 { ok: false, error }`。LLM が空を返すと「(提案の生成に失敗しました)」を成功として残す |
| 今の相手 | `/ui/userapps/furusato` |
| 変わること | 1 秒で枠の数字が見え、提案は push で届く。空の返事は `empty-answer` で失敗にし、残さない |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## furusato.suggestion.latest

| 項目 | 内容 |
|---|---|
| 目的 | 最後の提案を読む |
| 口 | `GET /plugins/furusato-nozei/api/suggestions/latest` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `year` | 数 | 任意 | 既定は今年 |

成功は `200 { suggestion }`。無ければ null。

| 入力・状況 | 期待結果 |
|---|---|
| 提案の無い年 | `{ suggestion: null }` |

## furusato.gift.list

| 項目 | 内容 |
|---|---|
| 目的 | 返礼品の記録を一覧する |
| 口 | `GET /plugins/furusato-nozei/api/gifts` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `year` | 数 | 任意 | 省くか数でないと全部の年 |

成功は `200 { gifts: Gift[] }`。寄付した日の新しい順。

| 入力・状況 | 期待結果 |
|---|---|
| `year=2026` | その年だけ |

## furusato.gift.create

| 項目 | 内容 |
|---|---|
| 目的 | 寄付した返礼品を記録する |
| 口 | `POST /plugins/furusato-nozei/api/gifts` |
| 副作用 | 行を足し、寄付の金額を系列 `furusato_donation_yen` に残す |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `municipality`、`product_name` | 文字列 | 必須 | 空白を除いて 1 文字以上 |
| `amount_yen` | 数 | 必須 | 四捨五入して 1 以上 |
| `year` | 数 | 任意 | 既定は今年 |
| `donated_at` | 文字列 | 任意 | 既定は今日 |
| `category`、`expected_ship_start`、`expected_ship_end`、`arrived_at`、`source_url`、`image_url`、`memo` | 文字列 | 任意 | 文字列でなければ null |

成功は `200 { ok: true, gift: Gift }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `municipality / product_name / amount_yen は必須` | 0 | 必須の項目が無い | 要求を直す |

| 入力・状況 | 期待結果 |
|---|---|
| 同じ内容を 2 回送る | 2 行できる |

## furusato.gift.read

| 項目 | 内容 |
|---|---|
| 目的 | 返礼品を一つ読む |
| 口 | `GET /plugins/furusato-nozei/api/gifts/{id}` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

要求の項目は無い。

成功は `200 { gift: Gift }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 無い番号 | 404 |

## furusato.gift.edit

| 項目 | 内容 |
|---|---|
| 目的 | 返礼品を直す。届いた日を入れるのにも使う |
| 口 | `PATCH /plugins/furusato-nozei/api/gifts/{id}` |
| 副作用 | 行を変える |

`furusato.gift.create` と同じ項目のうち、変えたいものだけを送る。文字列の項目は null で消せる。ただし `municipality` と `product_name` は消せない。

成功は `200 { ok: true, gift: Gift }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |
| 400 `municipality / product_name は空にできません` | 0 | `municipality` か `product_name` を null にした | 値を入れて送り直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ arrived_at: "2026-03-01" }` | 届いた日が入り、発送の知らせの対象から外れる |

## furusato.gift.delete

| 項目 | 内容 |
|---|---|
| 目的 | 返礼品を消す |
| 口 | `DELETE /plugins/furusato-nozei/api/gifts/{id}` |
| 副作用 | 行を消す。`furusato_donation_yen` の記録は残る |

要求の項目は無い。

成功は `200 { ok: true }`。無い番号でも同じ。

| 入力・状況 | 期待結果 |
|---|---|
| 2 回目 | `ok` |

## furusato.bookmark.list

| 項目 | 内容 |
|---|---|
| 目的 | 気になる品を一覧する |
| 口 | `GET /plugins/furusato-nozei/api/bookmarks` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `status` | 文字列 | 任意 | `watching`、`donated`、`dismissed`。ほかの値は無いものとする |

成功は `200 { bookmarks: GiftBookmark[] }`。新しい順。

| 入力・状況 | 期待結果 |
|---|---|
| `status=watching` | 見ている品だけ |

## furusato.bookmark.create

| 項目 | 内容 |
|---|---|
| 目的 | ふるさと納税のページから、気になる品を残す |
| 口 | `POST /plugins/furusato-nozei/api/bookmarks` |
| 認証と認可 | `同じ端末`。拡張機能の出所 (`chrome-extension://…`) は同じ出所と見なさないので、今の C++ の版では拡張機能からの追加が 403 になる (2026-12-25 に、この版を動かして確かめた)。拡張機能の出所を通す必要がある |
| 副作用 | 行を足す。同じ `url` で `watching` の行があれば、足さずにそれを返す |
| 使う相手 | `extension` (Chrome 拡張の「ふるさと納税」) |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `url`、`product_name` | 文字列 | 必須 | 空白を除いて 1 文字以上 |
| `amount_yen` | 数 | 任意 | 四捨五入 |
| `site`、`municipality`、`image_url`、`category`、`memo` | 文字列 | 任意 | 文字列でなければ null |

成功は `200 { ok: true, bookmark: GiftBookmark }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `url / product_name は必須` | 0 | 必須の項目が無い | 要求を直す |
| 403 `same-machine access required` | 0 | 拡張機能から呼んだ | 直すまでは画面から足す |

| 入力・状況 | 期待結果 |
|---|---|
| 同じ `url` を 2 回送る | 同じ行 |
| 見送った品をもう一度送る | 新しい行 |

## furusato.bookmark.edit

| 項目 | 内容 |
|---|---|
| 目的 | 気になる品の状態を変える。寄付したら返礼品にする |
| 口 | `PATCH /plugins/furusato-nozei/api/bookmarks/{id}` |
| 副作用 | 行を変える。`status: donated` と `amount_yen` がそろうと、返礼品の行も足す |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `status` | 文字列 | 任意 | `watching`、`donated`、`dismissed` |
| `memo` | 文字列 | 任意 | 文字列のときだけ |
| `amount_yen` | 数 | 任意 | `donated` のとき、寄付した金額 |
| `year`、`donated_at`、`municipality`、`expected_ship_start`、`expected_ship_end` | 数、文字列 | 任意 | `donated` のとき、返礼品に入れる |

成功は `200 { ok: true, bookmark }`。返礼品にしたときは `gift` も返す。寄付の金額は、`furusato.gift.create` と同じ系列に残す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ status: "donated", amount_yen: 10000 }` | `gift` ができ、`converted_gift_id` が入る |
| 同じ要求を 2 回送る | 返礼品は 1 つ。2 回目は、先に作った `gift` を返す |
| 作った返礼品を消してから、もう一度送る | 新しい返礼品ができる |

## furusato.bookmark.delete

| 項目 | 内容 |
|---|---|
| 目的 | 気になる品を消す |
| 口 | `DELETE /plugins/furusato-nozei/api/bookmarks/{id}` |
| 副作用 | 行を消す |

要求の項目は無い。

成功は `200 { ok: true }`。無い番号でも同じ。

| 入力・状況 | 期待結果 |
|---|---|
| 返礼品にした後で消す | 返礼品は残る |
