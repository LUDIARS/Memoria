# プロフィール (`settings-profile`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#settings-profile`

必須パーツ:

- `setting-body`: 日記で、食べすぎや不足が分かるようにします。
- `setting-diary-memo`: 自分の事情に合った日記にします。

## 読む

### `setting-ai.get`

AI の使い方の設定と、この Memoria の様子。段は `read`。使うパーツ: `setting-body`、`setting-diary-memo`

今の口: `GET /api/llm/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `config.diary_global_memo` | 文字 | 必ず |
| `config.user_profile.activity_level` | `sedentary` `light` `moderate` `active` `very_active` | 必ず |
| `config.user_profile.age` | 数 (空あり) | 無い時がある |
| `config.user_profile.height_cm` | 数 (空あり) | 無い時がある |
| `config.user_profile.sex` | 文字 | 必ず |
| `config.user_profile.weight_kg` | 数 (空あり) | 無い時がある |

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

config には、伏せた鍵の欄と、ローカル LLM の欄もある。画面では使わない。

### `setting-flags.get`

機能の入切と、表示の設定。段は `read`。使うパーツ: `setting-speed`

今の口: `GET /api/privacy/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `settings.workplace_max_speed_kmh` | 数 | 必ず |

## 行う

### `setting-body.save`

からだの値を保存する。段は `write`。使うパーツ: `setting-body`

今の口: `PATCH /api/llm/config`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `age` | 数 (空あり) | 必須 | 入力欄「年齢」 |
| `sex` | 文字 | 必須 | 入力欄「性別」 |
| `weight_kg` | 数 (空あり) | 必須 | 入力欄「体重 (kg)」 |
| `height_cm` | 数 (空あり) | 必須 | 入力欄「身長 (cm)」 |
| `activity_level` | `sedentary` `light` `moderate` `active` `very_active` | 必須 | 入力欄「運動の量」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

画面の口は、平らな入力を受けて、今の口の形に組み直す。今の口は { user_profile: { … } } を受ける。数の欄を送らないと、その値は消える。

### `setting-memo.save`

日記にいつも添えるメモを保存する。段は `write`。使うパーツ: `setting-diary-memo`

今の口: `PATCH /api/llm/config`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `diary_global_memo` | 文字 | 必須 | 入力欄「メモ」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

### `setting-flags.save`

機能の入切と、表示の設定を保存する。段は `write`。使うパーツ: `setting-speed`

今の口: `PATCH /api/privacy/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `workplace_max_speed_kmh` | 数 | 任意 | 入力欄「速さ (km/h)」 |

答えの中身は使わない。行えたかどうかだけを見る。

書いた欄だけを直す。形の違う値は断らずに無視し、数は決まった範囲に丸める。
