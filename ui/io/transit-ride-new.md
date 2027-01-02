# 乗車を記録する (`transit-ride-new`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#transit-ride-new`

受け取る値 (`#transit-ride-new?名前=値`): `from`、`to`

必須パーツ:

- `transit-ride-new`: GPS で拾えなかった乗車も残します。

## 行う

### `transit-rides.add`

乗車を記録する。段は `write`。使うパーツ: `transit-ride-new`

今の口: `POST /api/transit/rides`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `from_station` | 文字 | 必須 | 入力欄「出発の駅」 |
| `to_station` | 文字 | 必須 | 入力欄「到着の駅」 |
| `line_name` | 文字 | 任意 | 入力欄「路線」 |
| `train_type` | 文字 | 任意 | 入力欄「種別」 |
| `departure_at` | ISO 8601 の時刻 | 任意 | 入力欄「出発の時刻」 |
| `arrival_at` | ISO 8601 の時刻 | 任意 | 入力欄「到着の時刻」 |
| `fare_yen` | 整数 | 任意 | 入力欄「運賃 (円)」 |
| `duration_min` | 整数 | 任意 | 入力欄「かかった時間 (分)」 |
| `notes` | 文字 | 任意 | 入力欄「メモ」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `from_station / to_station required`: 出発の駅と到着の駅を入れてください。

## 移る先

`#transit-rides`
