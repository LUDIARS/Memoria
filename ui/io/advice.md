# AI のアドバイス (`advice`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

直近 1 週間の記録を見て、AI が次にするとよい事を書きます。

開く所: `#advice`

必須パーツ:

- `advice-today`: 自分の記録から、次に何をするとよいかを知ります。

## 読む

### `advice.latest`

いちばん新しい AI のアドバイス。段は `read`。使うパーツ: `advice-today`

今の口: `GET /api/ai/advice/latest`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `advice` | 組 (空あり) | 必ず |
| `advice.body_md` | 文字 | 無い時がある |
| `advice.created_at` | ISO 8601 の時刻 | 無い時がある |
| `advice.for_date` | 文字 | 無い時がある |

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

data_summary (元にした物の数) も返るが、画面では使わない。

## 行う

### `advice.write`

直近 1 週間の記録から、AI にアドバイスを書かせる。段は `write`。使うパーツ: `advice-today`

今の口: `POST /api/ai/advice/run-now`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

書き終えてから返る (4 分まで)。AI が失敗した時は 500 で、error に AI の側の文が入る (決まった語ではない)。

## 移る先

`#hub-ai`
