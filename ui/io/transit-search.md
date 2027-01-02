# 経路を調べる (`transit-search`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#transit-search`

受け取る値 (`#transit-search?名前=値`): `from`、`to`

必須パーツ:

- `transit-station-pick`: 出発と到着の駅を、打ち間違えずに決めます。
- `transit-route`: 経路を開き、乗ったらそのまま残します。

## 読む

### `transit-stations.find`

名前の一部に合う駅。今いる所に近い駅と、大きな駅から。段は `read`。使うパーツ: `transit-station-pick`

今の口: `GET /api/transit/stations/local`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `q` | 文字 | 任意 | `{$state.q}` |
| `limit` | 整数 | 任意 | `8` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].is_terminal` | 真偽 | 必ず |
| `items[].lines` | 文字の並び | 必ず |
| `items[].name` | 文字 | 必ず |
| `items[].prefecture` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「合う駅がありません。住所は、上の「そのまま使う」で入れられます。」

名前が空なら、空の並びを返す。その時は gps_source が付かない。limit は 1 から 50。

## 行う

### `transit-rides.add`

乗車を記録する。段は `write`。使うパーツ: `transit-route`

今の口: `POST /api/transit/rides`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `from_station` | 文字 | 必須 | `{$props.start}` |
| `to_station` | 文字 | 必須 | `{$props.end}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `from_station / to_station required`: 出発の駅と到着の駅を入れてください。

## 移る先

`#transit-ride-new`、`#transit-rides`、`#transit-search`
