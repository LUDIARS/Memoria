# 外のサービスとのつなぎ (`settings-api`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

鍵の値は、ここでは見せず、入れる事もできません。今の画面で入れます。

開く所: `#settings-api`

必須パーツ:

- `setting-github`: 日記にコミットが出るようにします。
- `setting-maps`: 地図が出るようにします。
- `setting-personality`: 自分の傾向を外へ渡すかどうかを決めます。

## 読む

### `setting-ai.get`

AI の使い方の設定と、この Memoria の様子。段は `read`。使うパーツ: `setting-openai`

今の口: `GET /api/llm/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `config.openai_api_key_set` | 真偽 | 必ず |
| `config.openai_model` | 文字 | 必ず |

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

config には、伏せた鍵の欄と、ローカル LLM の欄もある。画面では使わない。

### `setting-github.get`

GitHub につなぐ設定。段は `read`。使うパーツ: `setting-github`

今の口: `GET /api/diary/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `github_repos` | 文字の並び | 必ず |
| `github_token_set` | 真偽 | 必ず |
| `github_user` | 文字 | 必ず |

### `setting-maps.get`

地図の鍵があるか。段は `read`。使うパーツ: `setting-maps`

今の口: `GET /api/maps/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `hasKey` | 真偽 | 必ず |

今の口は、鍵の値 (apiKey) も返す。画面の口は、hasKey だけを返す。

### `setting-tracks.get`

軌跡の描き方。段は `read`。使うパーツ: `setting-track-drawing`

今の口: `GET /api/tracks/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `decimate_meters` | 数 | 必ず |
| `show_polyline` | 真偽 | 必ず |

### `log-sampling.show`

アプリと Steam の記録を取っているかと、Steam につなぐ設定。段は `read`。使うパーツ: `setting-steam`

今の口: `GET /api/activity/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `steam_api_key_set` | 真偽 | 必ず |
| `steam_id` | 文字 | 必ず |

鍵の値は返らない。

### `setting-personality.get`

性格の傾向を、外のサービスへ渡しているか。段は `read`。使うパーツ: `setting-personality`

今の口: `GET /api/personality-export/status`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `enabled` | 真偽 | 必ず |
| `expiresAt` | ISO 8601 の時刻 (空あり) | 無い時がある |
| `hasToken` | 真偽 | 必ず |
| `issuedAt` | ISO 8601 の時刻 (空あり) | 無い時がある |

## 行う

### `setting-openai.save`

OpenAI の既定のモデルを保存する。段は `write`。使うパーツ: `setting-openai`

今の口: `PATCH /api/llm/config`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `openai_model` | 文字 | 必須 | 入力欄「既定のモデル」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

鍵はここでは送らない。送らなければ、前の鍵が残る。

### `setting-github.save`

GitHub の名前を保存する。段は `write`。使うパーツ: `setting-github`

今の口: `POST /api/diary/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `github_user` | 文字 | 必須 | 入力欄「ユーザーの名前」 |

答えの中身は使わない。行えたかどうかだけを見る。

鍵はここでは送らない。送らなければ、前の鍵が残る。

### `setting-github.check`

保存してある GitHub の鍵が使えるかを確かめる。段は `write`。使うパーツ: `setting-github`

今の口: `POST /api/diary/test-github`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `error` | 文字 | 無い時がある |
| `hint` | 文字 | 無い時がある |
| `login` | 文字 | 無い時がある |
| `ok` | 真偽 | 必ず |
| `probes` | 並び | 無い時がある |
| `probes[].body` | 文字 | 無い時がある |
| `probes[].error` | 文字 | 無い時がある |
| `probes[].name` | 文字 | 無い時がある |
| `probes[].status` | 整数 | 無い時がある |
| `scopes` | 文字 | 無い時がある |

鍵が使えなくても 200 で、ok が false になる。鍵が無い時の error は「no token saved」。何も書き換えない。

### `setting-maps.find-key`

この PC の gcloud から、地図の鍵を探して保存する。段は `human`。行う前に確かめる。使うパーツ: `setting-maps`

今の口: `POST /api/maps/config/auto-fetch`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `error` | 文字 | 無い時がある |
| `ok` | 真偽 | 必ず |
| `picked` | 形の決まらない値 | 無い時がある |
| `project` | 文字 | 無い時がある |
| `reason` | `not_installed` `not_authenticated` `no_project` `no_keys` `no_string` `exec_failed` | 無い時がある |

見つからなくても 200 で、ok が false になる。今の口は、見つけた鍵の値も返す。画面の口は、鍵の値を落とす。

### `setting-tracks.save`

軌跡の描き方を保存する。段は `write`。使うパーツ: `setting-track-drawing`

今の口: `PATCH /api/tracks/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `decimate_meters` | 数 | 必須 | 入力欄「間引く距離 (m)」 |
| `show_polyline` | 真偽 | 必須 | 入力欄「点を線でつなぐ」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `decimate_meters must be 0-1000`: 間引く距離は、0 から 1000 で入れてください。

### `setting-steam.save`

Steam の番号を保存する。段は `write`。使うパーツ: `setting-steam`

今の口: `PATCH /api/activity/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `steam_id` | 文字 | 必須 | 入力欄「SteamID64」 |

答えの中身は使わない。行えたかどうかだけを見る。

鍵はここでは送らない。送らなければ、前の鍵が残る。

### `setting-personality.switch`

性格の傾向を外へ渡す、やめる。段は `human`。行う前に確かめる。使うパーツ: `setting-personality`

今の口: `PATCH /api/personality-export/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `enabled` | 真偽 | 必須 | `false`、`true` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid JSON body`: 送った中身を読めませんでした。画面を開き直してください。
- `enabled must be a boolean`: 送った中身を読めませんでした。画面を開き直してください。

### `setting-personality.revoke`

性格の傾向を渡すための鍵を使えなくする。段は `human`。行う前に確かめる。使うパーツ: `setting-personality`

今の口: `DELETE /api/personality-export/token`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

## 移る先

`#projects`、`/ui/settings/api`
