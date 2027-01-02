# 乗車の記録 (`transit-rides`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#transit-rides`

必須パーツ:

- `transit-ride-list`: いつ、どこからどこへ乗ったかを見ます。

## 読む

### `transit-rides.list`

乗車の記録。段は `read`。使うパーツ: `transit-ride-list`

今の口: `GET /api/transit/rides`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$state.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].arrival_at` | 文字 (空あり) | 無い時がある |
| `items[].departure_at` | 文字 (空あり) | 無い時がある |
| `items[].detected_from_gps` | 真偽 | 必ず |
| `items[].duration_min` | 数 (空あり) | 無い時がある |
| `items[].fare_yen` | 数 (空あり) | 無い時がある |
| `items[].from_station` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].line_name` | 文字 (空あり) | 無い時がある |
| `items[].max_speed_kmh` | 数 (空あり) | 無い時がある |
| `items[].notes` | 文字 (空あり) | 無い時がある |
| `items[].recorded_at` | 文字 | 必ず |
| `items[].segments` | 並び | 必ず |
| `items[].segments[].from_station` | 文字 | 無い時がある |
| `items[].segments[].line` | 文字 (空あり) | 無い時がある |
| `items[].segments[].to_station` | 文字 | 無い時がある |
| `items[].to_station` | 文字 | 必ず |
| `items[].train_type` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「乗車の記録はありません。」

日付を渡すと、その日の全部を時刻の順に返す。渡さなければ、新しく記録した順に limit 件 (200 まで)。recorded_at は世界標準時の「年-月-日 時:分:秒」で、時刻の帯の印が付いていない。

## 行う

### `transit-rides.detect`

GPS の記録から、乗車を探して足す。段は `write`。使うパーツ: `transit-detect`

今の口: `POST /api/transit/detect`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `inserted` | 整数 | 必ず |
| `skipped_dup` | 整数 | 必ず |
| `windows` | 整数 | 必ず |

since を渡さなければ、24 時間前から探す。

### `transit-rides.remove`

乗車の記録を消す。段は `human`。行う前に確かめる。使うパーツ: `transit-ride-list`

今の口: `DELETE /api/transit/rides/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。

無い番号でも断らず、deleted が 0 になる。

## 移る先

`#transit-ride-new`、`#transit-search`
