# 開発量 (`throughput`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

日ごとのマージ、コミット、足した行数です。

開く所: `#throughput`

必須パーツ:

- `log-throughput`: 作る速さの移り変わりを見るためです。

## 読む

### `log-throughput.show`

日ごとのマージ、コミット、足した行数。段は `read`。使うパーツ: `log-throughput`

今の口: `GET /api/dev-throughput`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `days` | 整数 | 任意 | `{$state.days\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `days` | 並び | 必ず |
| `days[].codeAdditions` | 整数 (空あり) | 無い時がある |
| `days[].commits` | 整数 (空あり) | 無い時がある |
| `days[].day` | 文字 | 必ず |
| `days[].rvMerged` | 整数 (空あり) | 無い時がある |
| `sync.lastError` | 文字 (空あり) | 無い時がある |
| `sync.lastFinishedAt` | ISO 8601 の時刻 (空あり) | 無い時がある |
| `sync.running` | 真偽 | 必ず |

1 件も無い時: 「まだ集計していません。」

90 日まで。空の数は、まだ集計していない日。日付は日本時間。

## 行う

### `log-throughput.collect`

開発量を、いま集計する。段は `write`。使うパーツ: `log-throughput`

今の口: `POST /api/dev-throughput/sync`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

裏で始まる。終わると lastFinishedAt が変わる。

## 移る先

`#hub-worklog`
