# 記録と表示 (`settings-privacy`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#settings-privacy`

必須パーツ:

- `setting-records`: 残したくない物と、見せたくない物を切ります。

## 読む

### `setting-flags.get`

機能の入切と、表示の設定。段は `read`。使うパーツ: `setting-records`、`setting-reminder`、`setting-workplace`

今の口: `GET /api/privacy/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `settings.meals_enabled` | 真偽 | 必ず |
| `settings.meals_visible` | 真偽 | 必ず |
| `settings.tasks_reminder_enabled` | 真偽 | 必ず |
| `settings.tasks_reminder_hour` | 整数 | 必ず |
| `settings.tasks_reminder_minute` | 整数 | 必ず |
| `settings.tasks_reminder_nuntius_enabled` | 真偽 | 必ず |
| `settings.tasks_reminder_nuntius_url` | 文字 | 必ず |
| `settings.tracks_enabled` | 真偽 | 必ず |
| `settings.tracks_visible` | 真偽 | 必ず |
| `settings.workplace_geo_enabled` | 真偽 | 必ず |
| `settings.workplace_match_radius_m` | 整数 | 必ず |

## 行う

### `setting-flags.save`

機能の入切と、表示の設定を保存する。段は `write`。使うパーツ: `setting-records`、`setting-reminder`、`setting-workplace`

今の口: `PATCH /api/privacy/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `tracks_enabled` | 真偽 | 任意 | 入力欄「軌跡を記録する」 |
| `tracks_visible` | 真偽 | 任意 | 入力欄「軌跡を画面に出す」 |
| `meals_enabled` | 真偽 | 任意 | 入力欄「食事を記録する」 |
| `meals_visible` | 真偽 | 任意 | 入力欄「食事を画面に出す」 |
| `workplace_geo_enabled` | 真偽 | 任意 | 入力欄「今いる所から、作業場所を決める」 |
| `workplace_match_radius_m` | 整数 | 任意 | 入力欄「同じ場所とみなす距離 (m)」 |
| `tasks_reminder_enabled` | 真偽 | 任意 | 入力欄「毎朝、残っているタスクを知らせる」 |
| `tasks_reminder_hour` | 整数 | 任意 | 入力欄「時」 |
| `tasks_reminder_minute` | 整数 | 任意 | 入力欄「分」 |
| `tasks_reminder_nuntius_enabled` | 真偽 | 任意 | 入力欄「Nuntius にも送る」 |
| `tasks_reminder_nuntius_url` | 文字 | 任意 | 入力欄「Nuntius の住所」 |

答えの中身は使わない。行えたかどうかだけを見る。

書いた欄だけを直す。形の違う値は断らずに無視し、数は決まった範囲に丸める。

## 移る先

`#workplaces`
