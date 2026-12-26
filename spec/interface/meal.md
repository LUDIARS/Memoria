# meal — 食事 API

食事の記録と、写真や名前からのカロリーの推定。正本は `native/server/src/meals/`。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `既知の端末` |
| 使う相手 | `browser` (画面 `/ui/meals`)、`discord` (Memoria の中の Bot。`/api/meals` と `/api/meals/manual` だけ)、`genius` (一覧の読み取りだけ) |
| `waitMs` | 1000 |

## MealRow

`meals` の行をそのまま返す。

| 項目 | 型 | 内容 |
|---|---|---|
| `id` | 整数 | 番号 |
| `photo_path` | 文字列 | 写真のファイル名。写真が無ければ空 |
| `eaten_at`、`eaten_at_source` | ISO 8601 の UTC、文字列 | 食べた時刻と、その出どころ (`manual`、`exif`、`post`) |
| `lat`、`lon`、`location_label`、`location_source` | 数か null、文字列か null、文字列 | 場所と、その出どころ。無ければ `none` |
| `description`、`calories`、`items_json`、`nutrients_json` | 文字列か null | 解析の結果。`calories` は整数の kcal。`_json` は JSON を文字列にしたもの |
| `ai_status`、`ai_error` | 文字列、文字列か null | `pending`、`done`、`error`。`error` のとき理由が入る |
| `user_note`、`user_corrected_description`、`user_corrected_calories` | 文字列か null、整数か null | 人が書いた値。あれば解析の結果より優先して見せる |
| `additions_json` | 文字列か null | 後から足した品 `{ name, calories, added_at }[]` を JSON の文字列にしたもの |
| `created_at`、`updated_at` | `YYYY-MM-DD HH:MM:SS` の UTC | 作った時刻と変えた時刻 |

解析 (写真、カロリー) は食事だけの行列で、1 件ずつ進める。

### チェーンに共通すること

- 封筒には小数を入れられない。要求の `lat` と `lon` は数の文字列で送り、返す `MealRow` の `lat` と `lon`、`nutrients` の値も文字列になる。
- `save` はすぐに書き、`analyze` と `estimate` は行列の順番を待つ。頼んでから書くまでに食事が消されたら、`save` は `not-found` で失敗する。
- どの仕事も組は同じ。今の口と起動のときに積んだ解析も、`meal-reanalyze` を `target` = 食事の番号で探せば見つかる ([chain.running](chain.md#chainrunning))。
- 取り消すと、LLM を打ち切る。待っていた行は、前の結果が残っていれば `done` に戻し、無ければ `error` (「取り消しました」) にする。
- 終わりの `data` の `meal` は、解析の後に読み直した行。

## meal.photo.create

| 項目 | 内容 |
|---|---|
| 目的 | 写真から食事を記録し、内容とカロリーを推定する |
| 口 | `POST /api/meals` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | `meals` に行を足し、写真のファイルを置く |
| 使う相手 | `browser`、`discord` |
| `timeoutMs` | 730000。保存 10 秒と、先に並んだ 7 件を含めて 90 秒の解析 8 件 |
| `retainMs` | 3600000 |
| `durable` | `true`。行と写真は残り、`pending` のまま残った写真は起動のときに解析し直す (1 回に 50 件まで) |
| `cancel` | `cooperative`。推定だけを止め、書いた行は残る |
| 同時に進める数 | 受け付けは 8。解析は 1 件ずつ。超えたら `CHAIN_BUSY` |
| 本文 | `multipart/form-data`。全体で 16 MiB まで。1 MiB を超える本文は `同じ端末` からだけ受ける。チェーンで始めるときは、フォームの項目 `ctx` に `ctx` の JSON を入れる。同じ要求かは、写真の SHA-256 とほかの項目で比べる |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `photo` | ファイル | 必須 | 1 バイト〜12 MiB |
| `eaten_at` | 日時の文字列 | 任意 | 読めなければ無いものとする。省くと写真の撮影時刻、それも無ければ今 |
| `lat`、`lon` | 数 | 任意 | 両方そろったときだけ使う。省くと写真の位置、それも無ければ近い時刻の位置の記録 |
| `user_note` | 文字列 | 任意 | 空白だけなら null |

### チェーンの形

```text
meal-photo
├─ save                       行と写真を残す
└─ analyze   after save       写真から内容とカロリーを推定する
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `save` | - | 必須 | `meal:MealRow` | `storage-failed` (再試行可)、`not-found` (再試行不可)。失敗したら行も写真も残らない | 自分 | 0.1 秒、上限 10 秒 |
| `analyze` | `save` | 任意 | `description:文字列, calories:整数か null, items:{ name, calories }[], nutrients:オブジェクトか null` | `llm-failed` (再試行可。期限切れも含む)、`photo-missing` (再試行不可)。食事の行は `ai_status: error` で残る | 自分から LLM (`meal_vision`) | 30 秒、上限 90 秒 |

- 深さは 2。単位の数は最大 3。推定が要るかは `save` の中で決まるので、要るときだけ後の単位が増える。
- `save` が失敗したら、後の単位は `skipped` にする。解析が失敗しても、根は `succeeded` にする。食事の記録が目的で、推定は付け足しだから。
- `save` の結果は確定した値で、呼び出し元はすぐ画面に出してよい。解析の値は、届いてから足す。
- 設定 `meals_auto_vision` が切れているときは、解析の単位を作らない。

### 応答とエラー

成功の `data` は `meal:MealRow`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `meals are disabled` | 0 | プライバシーの設定 `meals_enabled` が切れている | 設定で入れてから呼ぶ |
| 400 `multipart/form-data required` | 0 | 本文の種類か区切りが読めない | 要求を直す |
| 400 `photo (File) required`、`empty photo` | 0 | 写真が無い、または空 | 写真を付ける |
| 413 `photo too large (max 12582912 bytes)` | 0 | 写真が 12 MiB を超える | 縮めて送る |
| 413 `payload too large` | 0 | 本文が 16 MiB、または部品が 32 を超える | 縮めて送る |
| 500 `write photo: …` | 1 | 写真を書けない。行は残らない | 空きを確かめて出し直す |
| `CHAIN_BUSY` | 1 | 受け付けの上限 | 時間を置いて出し直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 設定 `meals_auto_vision` が切れている | `save` だけで `succeeded`。`ai_status` は `done` |
| 解析に 30 秒かかる | 1 秒で `pending`。`save` の結果に `meal` が入っている。解析の値は push で届く |
| 解析が 90 秒で終わらない | `analyze` は `failed` (`llm-failed`)、根は `succeeded`。行は `ai_status: error` |
| 同じ写真を 2 回送る | 2 行できる。写真の中身では見分けない |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `201 { meal }`。解析は裏の行列へ積み、終わりは伝えない。画面は `ai_status` を読み直して知る |
| 今の相手 | `/ui/meals`、`discord` |
| 変わること | 解析の終わりが push で届き、読み直しが要らなくなる |
| 並べて動かす間 | 呼ぶ側がすべて新しい口へ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## meal.manual.create

| 項目 | 内容 |
|---|---|
| 目的 | 写真の無い食事を、名前だけで記録する |
| 口 | `POST /api/meals/manual` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | `meals` に行を足す |
| 使う相手 | `browser`、`discord` |
| `timeoutMs` | 490000。保存と、先に並んだ分を含めて 60 秒の推定 8 件 |
| `retainMs` | 3600000 |
| `durable` | `true`。行は残る。推定は再起動で消える (出し直しは `meal.edit`) |
| `cancel` | `cooperative`。推定だけを止め、書いた行は残る |
| 同時に進める数 | 受け付けは 8。解析は 1 件ずつ。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `description` | 文字列 | 必須 | 空白を除いて 1 文字以上 |
| `eaten_at` | 日時の文字列 | 任意 | 読めなければ今 |
| `lat`、`lon` | 数 | 任意 | 両方そろったときだけ |
| `calories` | 数か、数の文字列 | 任意 | 四捨五入して整数。省くと推定する |
| `user_note` | 文字列 | 任意 | 空白だけなら null |

### チェーンの形

```text
meal-manual
├─ save                       行を残す
└─ estimate   after save      名前からカロリーを推定する (calories を省いたときだけ)
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `save` | - | 必須 | `meal:MealRow` | `storage-failed` (再試行可)、`not-found` (再試行不可)。失敗したら行も写真も残らない | 自分 | 0.01 秒、上限 1 秒 |
| `estimate` | `save` | 任意 | `calories:整数か null, nutrients:オブジェクトか null` | `llm-failed` (再試行可。期限切れも含む)、`not-estimable` (再試行不可。食べ物でないなど、推定できない)。食事の行は残る | 自分から LLM (`meal_calorie`) | 10 秒、上限 60 秒 |

- 深さは 2。単位の数は最大 3。推定が要るかは `save` の中で決まるので、要るときだけ後の単位が増える。
- `save` が失敗したら、後の単位は `skipped` にする。解析が失敗しても、根は `succeeded` にする。食事の記録が目的で、推定は付け足しだから。
- `save` の結果は確定した値で、呼び出し元はすぐ画面に出してよい。解析の値は、届いてから足す。
- 設定 `meals_auto_vision` が切れているときは、解析の単位を作らない。

### 応答とエラー

成功の `data` は `meal:MealRow`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `meals are disabled` | 0 | プライバシーの設定 `meals_enabled` が切れている | 設定で入れてから呼ぶ |
| 400 `json body required` | 0 | 本文が JSON のオブジェクトか配列でない | 要求を直す |
| 400 `description (string) required` | 0 | `description` が無いか空 | 名前を入れる |
| `CHAIN_BUSY` | 1 | 受け付けの上限 | 時間を置いて出し直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| `calories` を付けて送る | `save` だけで `succeeded`。`ai_status` は `done` |
| `calories` を省き、推定に 10 秒かかる | 1 秒で `pending`。推定は push で届き、`user_corrected_calories` に入る |
| 推定の答えが JSON でない | `estimate` は `failed`、根は `succeeded`。カロリーは null のまま |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `201 { meal }`。推定は裏へ積み、終わると `ai_status` が `done` か `error` になる。推定しない設定なら、初めから `done` |
| 今の相手 | `/ui/meals`、`discord` |
| 変わること | 推定の終わりと失敗が届く |
| 並べて動かす間 | 呼ぶ側がすべて新しい口へ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## meal.list

| 項目 | 内容 |
|---|---|
| 目的 | 食事を新しい順に読む |
| 口 | `GET /api/meals` |
| 副作用 | なし |
| 使う相手 | `browser`、`discord`、`genius` |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `from`、`to` | `eaten_at` と同じ形の文字列 | 任意 | 両端を含む。文字列として比べる |
| `limit` | 数 | 任意 | 既定 100、最大 500。負の数は上限なしになる |
| `offset` | 数 | 任意 | 既定 0 |

成功は `200 { meals: MealRow[], total }`。`total` は期間に入る全部の数。`meals_visible` が切れているときは、断らずに空の一覧を返す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 500 `Internal Server Error` (`text/plain`) | 0 | `limit` か `offset` が数でない | 数を渡す。400 で断るように直す |

| 入力・状況 | 期待結果 |
|---|---|
| `limit=500` | 500 件まで |
| 設定で隠している | `{ meals: [], total: 0 }` |

## meal.read

| 項目 | 内容 |
|---|---|
| 目的 | 一つの食事を読む |
| 口 | `GET /api/meals/{id}` |
| 副作用 | なし |
| 使う相手 | `browser` |

要求の項目は無い。

成功は `200 { meal: MealRow }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `meals are hidden` | 0 | 設定 `meals_visible` が切れている | 同じ |
| 404 `not found` | 0 | その番号の食事が無い (数でない番号も含む) | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| ある番号 | `meal` を返す |
| 無い番号 | 404 |

## meal.photo.read

| 項目 | 内容 |
|---|---|
| 目的 | 食事の写真を表示する |
| 口 | `GET /api/meals/{id}/photo` |
| 副作用 | なし |
| 使う相手 | `browser` |

要求の項目は無い。

成功は画像そのもの。`content-type` は保存した名前の拡張子から決め、`cache-control: private, max-age=86400` を付ける。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `meals are hidden` | 0 | 設定 `meals_visible` が切れている | 同じ |
| 404 `not found` | 0 | その番号の食事が無い (数でない番号も含む) | 一覧を読み直す |
| 404 `no photo`、`photo missing` | 0 | 写真の無い食事、またはファイルが無い | 写真の欄を出さない |

| 入力・状況 | 期待結果 |
|---|---|
| 写真のある食事 | 画像 |
| 手で書いた食事 | 404 `no photo` |

## meal.edit

| 項目 | 内容 |
|---|---|
| 目的 | 内容、時刻、場所、カロリーを直す |
| 口 | `PATCH /api/meals/{id}`。チェーンで始めるときは、同じ path の `POST` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | `meals` の行を変える |
| 使う相手 | `browser` |
| `timeoutMs` | 490000。`meal.manual.create` と同じ |
| `retainMs` | 3600000 |
| `durable` | `true` |
| `cancel` | `cooperative`。推定だけを止め、書いた行は残る |
| 同時に進める数 | 受け付けは 8。解析は 1 件ずつ。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `user_note`、`user_corrected_description` | 文字列 | 任意 | 空なら null にする |
| `user_corrected_calories` | 数か null | 任意 | 四捨五入して整数。null で消す |
| `eaten_at` | 日時の文字列 | 任意 | 読めなければ変えない |
| `lat`、`lon` | 数か null | 任意 | 両方そろったときだけ。両方 null で場所を消す |

### チェーンの形

```text
meal-edit
├─ save                       行を変える
└─ estimate   after save      名前を直してカロリーを null にしたときだけ、推定し直す
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `save` | - | 必須 | `meal:MealRow` | `storage-failed` (再試行可)、`not-found` (再試行不可)。失敗したら行も写真も残らない | 自分 | 0.01 秒、上限 1 秒 |
| `estimate` | `save` | 任意 | `calories:整数か null, nutrients:オブジェクトか null` | `llm-failed` (再試行可。期限切れも含む)、`not-estimable` (再試行不可。食べ物でないなど、推定できない)。食事の行は残る | 自分から LLM (`meal_calorie`) | 10 秒、上限 60 秒 |

- 深さは 2。単位の数は最大 3。推定が要るかは `save` の中で決まるので、要るときだけ後の単位が増える。
- `save` が失敗したら、後の単位は `skipped` にする。解析が失敗しても、根は `succeeded` にする。食事の記録が目的で、推定は付け足しだから。
- `save` の結果は確定した値で、呼び出し元はすぐ画面に出してよい。解析の値は、届いてから足す。
- 設定 `meals_auto_vision` が切れているときは、解析の単位を作らない。

### 応答とエラー

成功の `data` は `meal:MealRow`。型の合わない項目は、断らずに無視する。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `meals are disabled` | 0 | プライバシーの設定 `meals_enabled` が切れている | 設定で入れてから呼ぶ |
| 404 `not found` | 0 | その番号の食事が無い (数でない番号も含む) | 一覧を読み直す |
| 400 `json body required` | 0 | 本文が JSON のオブジェクトか配列でない | 要求を直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| `user_note` だけを変える | `save` だけで `succeeded` |
| 名前を直し、カロリーを null にする | `pending` の後、推定が push で届く |
| 推定が失敗する | `estimate` は `failed`、根は `succeeded`。直した名前は残る |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `200 { meal }`。推定は裏へ積む |
| 今の相手 | `/ui/meals` |
| 変わること | 推定の終わりが届く |
| 並べて動かす間 | 呼ぶ側がすべて新しい口へ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## meal.delete

| 項目 | 内容 |
|---|---|
| 目的 | 食事を消す |
| 口 | `DELETE /api/meals/{id}` |
| 副作用 | 行と写真のファイルを消す。元に戻せない |
| 使う相手 | `browser` |

要求の項目は無い。

成功は `200 { ok: true }`。写真を消せなくても成功とし、記録に残す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `meals are disabled` | 0 | プライバシーの設定 `meals_enabled` が切れている | 設定で入れてから呼ぶ |
| 404 `not found` | 0 | その番号の食事が無い (数でない番号も含む) | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| ある番号 | `ok` |
| 2 回目 | 404 |

## meal.photo.reanalyze

| 項目 | 内容 |
|---|---|
| 目的 | 写真の解析をやり直す |
| 口 | `POST /api/meals/{id}/reanalyze` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 行の解析の結果を書き換える |
| 使う相手 | `browser` |
| `timeoutMs` | 730000。`meal.photo.create` と同じ |
| `retainMs` | 3600000 |
| `durable` | `true`。`pending` で残り、起動のときに解析し直す |
| `cancel` | `cooperative`。推定だけを止め、書いた行は残る |
| 同時に進める数 | 受け付けは 8。解析は 1 件ずつ。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
meal-reanalyze
├─ save                       行を pending に戻す
└─ analyze   after save       写真を解析し直す。写真が無ければ、代わりに estimate で名前から推定する
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `save` | - | 必須 | `meal:MealRow` | `not-found` (再試行不可) | 自分 | 0.01 秒、上限 1 秒 |
| `analyze` か `estimate` | `save` | 必須 | `meal.photo.create` と同じ | 同じ | 自分から LLM (`meal_vision`) | 30 秒、上限 90 秒 |

- 深さは 2。単位の数は 3。
- `analyze` が失敗したら根も失敗にする。解析が目的だから。
- 同じ食事を調べている仕事があれば、そこへ相乗りする。そのときの単位は、先の仕事のもの (`save` は無い)。

### 応答とエラー

成功の `data` は `meal:MealRow`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `meals are disabled` | 0 | プライバシーの設定 `meals_enabled` が切れている | 設定で入れてから呼ぶ |
| 404 `not found` | 0 | その番号の食事が無い (数でない番号も含む) | 一覧を読み直す |
| `CHAIN_BUSY` | 1 | 受け付けの上限 | 時間を置いて出し直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 1 秒以内に終わる | `succeeded` の応答一つ |
| 30 秒かかる | 1 秒で `pending`、解析の値は push で届く |
| LLM が失敗する | `analyze` と根が `failed`。行は `ai_status: error` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `200 { meal, queued: true }`。結果は `ai_status` を読み直して知る |
| 今の相手 | `/ui/meals` |
| 変わること | 解析の終わりと失敗が届く |
| 並べて動かす間 | 呼ぶ側がすべて新しい口へ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## meal.addition.create

| 項目 | 内容 |
|---|---|
| 目的 | 食事に品を足す |
| 口 | `POST /api/meals/{id}/additions` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | `additions_json` の末尾に足す |
| 使う相手 | `browser` |
| `timeoutMs` | 490000。`meal.manual.create` と同じ |
| `retainMs` | 3600000 |
| `durable` | `true`。推定は再起動で消える |
| `cancel` | `cooperative`。推定だけを止め、書いた行は残る |
| 同時に進める数 | 受け付けは 8。解析は 1 件ずつ。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `name` | 文字列 | 必須 | 空白を除いて 1〜200 文字 (UTF-16) |
| `calories` | 数か、数の文字列 | 任意 | 省くと推定する |
| `added_at` | 日時の文字列 | 任意 | 既定は今 |

### チェーンの形

```text
meal-addition
├─ save                       品を足す
└─ estimate   after save      品のカロリーを推定する (calories を省いたときだけ)
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `save` | - | 必須 | `meal:MealRow` | `storage-failed` (再試行可)、`not-found` (再試行不可)。失敗したら行も写真も残らない | 自分 | 0.01 秒、上限 1 秒 |
| `estimate` | `save` | 任意 | `calories:整数か null, nutrients:オブジェクトか null` | `llm-failed` (再試行可。期限切れも含む)、`not-estimable` (再試行不可。食べ物でないなど、推定できない)。食事の行は残る | 自分から LLM (`meal_calorie`) | 10 秒、上限 60 秒 |

- 深さは 2。単位の数は最大 3。推定が要るかは `save` の中で決まるので、要るときだけ後の単位が増える。
- `save` が失敗したら、後の単位は `skipped` にする。解析が失敗しても、根は `succeeded` にする。食事の記録が目的で、推定は付け足しだから。
- `save` の結果は確定した値で、呼び出し元はすぐ画面に出してよい。解析の値は、届いてから足す。
- 設定 `meals_auto_vision` が切れているときは、解析の単位を作らない。
- 推定は品の番号で書き戻す。待つ間に前の品を消すと番号がずれるので、名前も同じ品を探して書く。

### 応答とエラー

成功の `data` は `meal:MealRow`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `meals are disabled` | 0 | プライバシーの設定 `meals_enabled` が切れている | 設定で入れてから呼ぶ |
| 404 `not found` | 0 | その番号の食事が無い (数でない番号も含む) | 一覧を読み直す |
| 400 `json body required` | 0 | 本文が JSON のオブジェクトか配列でない | 要求を直す |
| 400 `name (string) required`、`name too long (max 200)` | 0 | 名前が空、または長い | 名前を直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| `calories` を付ける | `save` だけで `succeeded` |
| 推定に 10 秒かかる | 1 秒で `pending`、その後 push |
| 推定が失敗する | 品は残り、`calories` は null |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `200 { meal }`。推定は裏へ積む |
| 今の相手 | `/ui/meals` |
| 変わること | 推定の終わりが届く |
| 並べて動かす間 | 呼ぶ側がすべて新しい口へ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## meal.addition.edit

| 項目 | 内容 |
|---|---|
| 目的 | 足した品を直す |
| 口 | `PATCH /api/meals/{id}/additions/{idx}` |
| 副作用 | その品を変える |
| 使う相手 | `browser` |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `name` | 文字列 | 任意 | 200 文字で切る |
| `calories` | 数か、数の文字列か null | 任意 | null で消す |
| `added_at` | 日時の文字列 | 任意 | 読めなければ変えない |

成功は `200 { meal: MealRow }`。推定はしない。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `meals are disabled` | 0 | プライバシーの設定 `meals_enabled` が切れている | 設定で入れてから呼ぶ |
| 404 `not found` | 0 | その番号の食事が無い (数でない番号も含む) | 一覧を読み直す |
| 400 `json body required` | 0 | 本文が JSON のオブジェクトか配列でない | 要求を直す |
| 400 `index out of range` | 0 | `idx` が 0 以上の整数でない、または品の数以上 | 食事を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 0 番の名前を直す | 直した `meal` |
| 品の数以上の番号 | 400 |

## meal.addition.delete

| 項目 | 内容 |
|---|---|
| 目的 | 足した品を消す |
| 口 | `DELETE /api/meals/{id}/additions/{idx}` |
| 副作用 | その品を消す。後ろの品の番号が一つずつ減る |
| 使う相手 | `browser` |

要求の項目は無い。

成功は `200 { meal: MealRow }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `meals are disabled` | 0 | プライバシーの設定 `meals_enabled` が切れている | 設定で入れてから呼ぶ |
| 404 `not found` | 0 | その番号の食事が無い (数でない番号も含む) | 一覧を読み直す |
| 400 `index out of range` | 0 | `idx` が 0 以上の整数でない、または品の数以上 | 食事を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 最後の一つを消す | `additions_json` は null |
