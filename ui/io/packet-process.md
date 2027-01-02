# プロセス 1 つの通信 (`packet-process`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#packet-process`

受け取る値 (`#packet-process?名前=値`): `process`、`minutes` (初めは 5)

必須パーツ:

- `packet-process-view`: 知らないアプリの正体と、つないだ相手を確かめます。

## 読む

### `packets.processes`

プロセスごとの通信。段は `read`。使うパーツ: `packet-process-view`

今の口: `GET /api/packet-monitor/processes`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `since_minutes` | 整数 | 任意 | `{$props.minutes\|num}` |
| `top_n` | 整数 | 任意 | `200` |
| `per_proc_top` | 整数 | 任意 | `50` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `processes[].inbound` | 並び | 必ず |
| `processes[].inbound[].count` | 整数 | 必ず |
| `processes[].inbound[].proto` | 文字 | 必ず |
| `processes[].inbound[].remote_ip` | 文字 | 必ず |
| `processes[].inbound[].remote_port` | 形の決まらない値 | 必ず |
| `processes[].inbound[].source` | 文字の並び | 必ず |
| `processes[].outbound` | 並び | 必ず |
| `processes[].outbound[].count` | 整数 | 必ず |
| `processes[].outbound[].proto` | 文字 | 必ず |
| `processes[].outbound[].remote_ip` | 文字 | 必ず |
| `processes[].outbound[].remote_port` | 形の決まらない値 | 必ず |
| `processes[].outbound[].source` | 文字の並び | 必ず |
| `processes[].paths` | 文字の並び | 必ず |
| `processes[].pids` | 整数の並び | 必ず |
| `processes[].process` | 文字 | 必ず |

1 件も無い時: 「この期間には、もう通信していません。」、「記録はありません。」

since_minutes は 1 から 60。source は sysmon か、いまの接続。

## 行う

### `packets.identify-process`

プロセスが何のアプリかを、AI に聞く。段は `write`。使うパーツ: `packet-process-view`

今の口: `POST /api/packet-monitor/identify-process`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `process` | 文字 | 必須 | `{process}` |
| `pids` | 整数の並び | 任意 | `{pids}` |
| `paths` | 文字の並び | 任意 | `{paths}` |
| `outbound` | 並び | 任意 | `{outbound}` |
| `inbound` | 並び | 任意 | `{inbound}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `category` | 文字 | 必ず |
| `confidence` | 数 | 必ず |
| `description` | 文字 | 必ず |
| `expected_behavior` | 文字 | 必ず |
| `product` | 文字 | 必ず |
| `vendor` | 文字 | 必ず |

断り:

- `process is required`: プロセスが選ばれていません。一覧から開き直してください。

分からない時は product が Unknown。何も残さない。

## 移る先

`#packet-processes`
