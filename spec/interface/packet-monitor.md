# packet-monitor — パケット監視の読み取りと識別

PacketMonitor (別の仕組み) が書いた記録と、この端末の接続の一覧をまとめ、相手やプロセスが何かを調べる。正本は `native/server/src/packet_monitor/`。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/userapps/packets`) |
| `waitMs` | 1000 |

## packet.summary.read

| 項目 | 内容 |
|---|---|
| 目的 | アダプタごとに、どこと通信したかをまとめて見る |
| 口 | `GET /api/packet-monitor/summary`。チェーンは、同じ path の `POST` で始める |
| 答え方 | [チェーン](chain.md) |
| 副作用 | なし。ただし、中身の読み取り ([packet.capture.inspect](#packetcaptureinspect)) の控えを捨てる |
| `timeoutMs` | 100000。接続の一覧 10 秒と、アダプタ 32 個を 4 個ずつ 10 秒で 80 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `false`。読み取りだけなので、消えたら出し直す |
| `cancel` | `cooperative` |
| 同時に進める数 | 1 (今も一つずつ進める)。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `since_minutes` | 数 | 任意 | 既定 0 (記録の全部)。0 未満は 0 |
| `top_n` | 数 | 任意 | 既定 20、1〜200 に寄せる |
| `resolve_ptr` | `0` かそれ以外 | 任意 | `0` なら名前の逆引きをしない |

### チェーンの形

```text
packet-summary
├─ processes                                          接続とプロセスを集める
└─ adapter × アダプタの数 (上限 200、並列 4)   after processes   記録を読んでまとめる
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `processes` | - | 必須 | `processCount:整数, hasSysmon:真偽` | `connections-unreadable` (再試行可)。Sysmon が無いだけなら `hasSysmon: false` | 自分 (Windows の接続の表と Sysmon の記録) | 0.5 秒、上限 10 秒 |
| `adapter`。`key` は記録のフォルダの名前 | - | 任意 | `Adapter` (下)。相手の一覧は、1 通に入る所まで | `log-unreadable` (再試行可) | 自分。ファイルの終わりの 32 MiB と、逆引き 1 件 350 ms まで | 1 秒、上限 10 秒 |

- 深さは 2。単位の数は最大 202。アダプタの単位は、`processes` が終わってから現れる。
- 一つのアダプタが失敗しても、ほかは止めない。
- `adapter` の結果は確定した値で、届いた所から見せてよい。

### 応答とエラー

成功の `data` は `log_root, available:真偽, reason, adapters:整数`。

`Adapter` は `adapter, alias, adapter_index, local_ips, packet_counts, outbound, inbound, outbound_hints`。

- `packet_counts` は `outbound, inbound, self_loop, off_adapter`。
- `outbound` と `inbound` は相手ごとのまとまりで、`key, is_domain, hint, derived_from_ptr, friendly_name, remotes, total_count, unique_ips, registered, is_localhost, processes`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `CHAIN_BUSY` | 1 | 前のまとめを作っている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 記録の場所が無い | `succeeded`。`available: false` と `reason` |
| アダプタが 3 つで 5 秒かかる | 1 秒で `pending`、アダプタごとに push が届く |
| 一つの記録が読めない | そのアダプタだけ `failed`、根は `succeeded` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 全部のアダプタを読み終えてから `200 { log_root, available, reason, adapters, generated_at }`。記録の場所が無いときも 200 で、`available: false` と理由を返す |
| 今の相手 | `/ui/userapps/packets` |
| 変わること | 1 秒で最初のアダプタが見える |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## packet.service.list

| 項目 | 内容 |
|---|---|
| 目的 | 名前の分かっている相手の表を読む |
| 口 | `GET /api/packet-monitor/well-known` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { items: { name, match: { type, value } }[] }`。`type` は `host_suffix` か `ip_cidr`。

| 入力・状況 | 期待結果 |
|---|---|
| いつでも | 本体に入っている表 |

## packet.process.list

| 項目 | 内容 |
|---|---|
| 目的 | プロセスごとの通信を見る |
| 口 | `GET /api/packet-monitor/processes` |
| 副作用 | なし |
| `waitMs` | 10000。Sysmon の記録を新しい順に読む。1 回の待ちの上限は 5 秒で、件数が多いほど延びる。30 秒は前の結果を使い回す。計って 1 秒に収まるなら 1000 へ戻す |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `since_minutes` | 数 | 任意 | 既定 5、1〜60 に寄せる |
| `top_n` | 数 | 任意 | 既定 30、1〜200 |
| `per_proc_top` | 数 | 任意 | 既定 10、1〜50 |

成功は `200 { available, reason, sysmon_available, process_count, processes, generated_at }`。`processes` の一つは `process, pids, paths, outbound, inbound, total_count` で、通信は `proto, remote_ip, remote_port, count, source`。Sysmon を読めないときは、今の接続だけで数え、`reason` に理由を入れる。

| 入力・状況 | 期待結果 |
|---|---|
| Sysmon が無い | `sysmon_available: false`。今の接続だけで答える |

## packet.registered.list

| 項目 | 内容 |
|---|---|
| 目的 | 知っている相手として印を付けたものを読む |
| 口 | `GET /api/packet-monitor/registered` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { items: { key, note, added_at }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 無い | `{ items: [] }` |

## packet.registered.add

| 項目 | 内容 |
|---|---|
| 目的 | 相手に「知っている」印を付ける |
| 口 | `POST /api/packet-monitor/registered` |
| 副作用 | `packet-monitor-registered.json` を書き換える。同じ `key` は上書き |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `key` | 文字列 | 必須 | 空白を除いて 1 文字以上 |
| `note` | 文字列 | 任意 |  |

成功は `201 { item: { key, note, added_at } }`。ファイルに書けなくても 201 を返し、再起動で消える。書けなければ 500 にするように直す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `key is required` | 0 | `key` が無い | 要求を直す |

| 入力・状況 | 期待結果 |
|---|---|
| 同じ `key` を 2 回 | 1 件のまま、`added_at` が新しくなる |

## packet.registered.remove

| 項目 | 内容 |
|---|---|
| 目的 | 印を外す |
| 口 | `DELETE /api/packet-monitor/registered/{key}` |
| 副作用 | 同じファイルを書き換える |

要求の項目は無い。

成功は `200 { ok }`。無い `key` なら `ok: false` で、404 にはしない。`key` は URL の決まりどおり 1 回だけ符号化して送る。Node 版は 2 回復号するので、`%` を含む `key` を消せないか、500 になる。

| 入力・状況 | 期待結果 |
|---|---|
| 無い `key` | `{ ok: false }` |

## packet.name.lookup

| 項目 | 内容 |
|---|---|
| 目的 | IP アドレスの名前を逆引きする |
| 口 | `POST /api/packet-monitor/lookup-ptr` |
| 副作用 | なし。結果はメモリに控える |
| 使う相手 | 今は呼ぶ所が無い |
| `waitMs` | 5000。`timeout_ms` の最大に合わせた |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `ips` | 文字列の配列 | 必須 | 文字列だけを、先頭から 20 件 |
| `timeout_ms` | 数 | 任意 | 既定 3000、100〜5000 |
| `force` | 真偽 | 任意 | 控えを使わない |

成功は `200 { results: { ip, name }[] }`。時間内に分からなければ `name` は空。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `ips[] is required` | 0 | 使えるものが無い | 要求を直す |

| 入力・状況 | 期待結果 |
|---|---|
| 21 件送る | 先頭の 20 件だけ |

## packet.endpoint.identify

| 項目 | 内容 |
|---|---|
| 目的 | 通信の相手が何のサービスかを推定する |
| 口 | `POST /api/packet-monitor/identify-with-ai` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | なし。通信の相手とプロセスの名前を LLM に渡す |
| `timeoutMs` | 190000。LLM の 90 秒と、列で前の 1 件を待つ 90 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `false` |
| `cancel` | `cooperative` |
| 同時に進める数 | 2。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `target` | 文字列 | 必須 | 相手のまとまりの `key` |
| `remotes` | `{ proto, remote_ip, remote_port, count }` の配列 | 任意 | 20 件まで使う |
| `processes` | 文字列の配列 | 任意 | 10 件まで使う |

### チェーンの形

```text
endpoint-identify
└─ judge                   LLM に聞く
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `judge` | - | 必須 | `name:文字列, confidence:0〜1 の数の文字列, reasoning:文字列, raw:文字列` (`raw` は 1000 文字まで) | `llm-failed` (時間切れも)、`unreadable-answer` (どちらも再試行可) | 自分から LLM (`endpoint_identify`) | 15 秒、上限 90 秒 |

- 深さは 2。単位の数は 2。
- 結果は推定で、画面は `confidence` を必ず一緒に見せる。

### 応答とエラー

成功の `data` は `judge` の結果と同じ。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `target is required` | 0 | `target` が無い | 要求を直す |
| `CHAIN_BUSY` | 1 | 前の識別を待っている | 時間を置いて出し直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| LLM がすぐ答える | `succeeded` の応答一つ |
| 15 秒かかる | 1 秒で `pending`、答えは push で届く |
| LLM が使えない | `judge` と根が `failed`。「Unknown」にはしない |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 分析の行列 (`ai_analysis`、一件ずつ) に積み、順番が来て終わるまで答えない。待ちに上限が無い。LLM が失敗しても 200 で「Unknown」を返すので、失敗と「分からない」が見分けられない |
| 今の相手 | `/ui/userapps/packets` |
| 変わること | 1 秒で受け付けが分かり、失敗は `failed` で届く |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## packet.process.identify

| 項目 | 内容 |
|---|---|
| 目的 | 通信しているプロセスが何のアプリかを推定する |
| 口 | `POST /api/packet-monitor/identify-process` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | なし。通信の相手とプロセスの名前を LLM に渡す |
| `timeoutMs` | 190000。LLM の 90 秒と、列で前の 1 件を待つ 90 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `false` |
| `cancel` | `cooperative` |
| 同時に進める数 | 2。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `process` | 文字列 | 必須 | exe の名前 |
| `pids` | 数の配列 | 任意 | 10 件まで |
| `paths` | 文字列の配列 | 任意 | 5 件まで。端末の path を LLM に渡す |
| `outbound`、`inbound` | `{ proto, remote_ip, remote_port, count }` の配列 | 任意 | 8 件ずつ |

### チェーンの形

```text
process-identify
└─ judge                   LLM に聞く
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `judge` | - | 必須 | `vendor, product, category, description, expected_behavior, confidence`。`confidence` は 0〜1 の数の文字列 | `llm-failed` (時間切れも)、`unreadable-answer` (どちらも再試行可) | 自分から LLM (`endpoint_identify`) | 15 秒、上限 90 秒 |

- 深さは 2。単位の数は 2。
- 結果は推定で、画面は `confidence` を必ず一緒に見せる。

### 応答とエラー

成功の `data` は `judge` の結果と同じ。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `process is required` | 0 | `process` が無い | 要求を直す |
| `CHAIN_BUSY` | 1 | 前の識別を待っている | 時間を置いて出し直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| LLM がすぐ答える | `succeeded` の応答一つ |
| 15 秒かかる | 1 秒で `pending`、答えは push で届く |
| LLM が使えない | `judge` と根が `failed`。「Unknown」にはしない |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 分析の行列 (`ai_analysis`、一件ずつ) に積み、順番が来て終わるまで答えない。待ちに上限が無い。LLM が失敗しても 200 で「Unknown」を返すので、失敗と「分からない」が見分けられない |
| 今の相手 | `/ui/userapps/packets` |
| 変わること | 1 秒で受け付けが分かり、失敗は `failed` で届く |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## packet.capture.inspect

| 項目 | 内容 |
|---|---|
| 目的 | ある相手との通信の中身を、短い間だけ読む |
| 口 | `POST /api/packet-monitor/inspect` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | `tshark` を起動して通信を読む。結果はメモリに控え、`packet.summary.read` を呼ぶまで残る |
| `timeoutMs` | 20000。読む時間の最大 15 秒に、`tshark` の後始末の 2 秒と余裕を足した |
| `retainMs` | 3600000。メモリの中だけ |
| `durable` | `false` |
| `cancel` | `cooperative`。`tshark` を止める。読めた所は返さない |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY`。今は上限が無く、呼ばれた数だけ `tshark` が動く |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `target` | 文字列 | 必須 | IPv4、IPv6、または RFC 1035 の名前 (253 文字まで) |
| `adapter_index` | 数 | 必須 | 1〜99 に寄せる |
| `max_packets` | 数 | 任意 | 既定 30、1〜200 |
| `max_seconds` | 数 | 任意 | 既定 5、1〜15 |

### チェーンの形

```text
packet-inspect
└─ capture                 tshark で読む
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `capture` | - | 必須 | なし。中身は `data` にある | `tshark-missing` (再試行不可)、`tshark-failed` (再試行可) | 自分の子プロセス (`tshark`) | `max_seconds`、上限 17 秒 |

- 深さは 2。単位の数は 2。
- 通信の中身が入るので、`durable` にせず、ファイルには残さない。結果は `data` だけに入れ、`capture` の単位には入れない。
- 相手のパケットが 1 つも無かったときは失敗にせず、`item.error` に理由を入れて `succeeded` にする。

### 応答とエラー

成功の `data` は `item, cached:真偽`。`item` は `target, adapter_index, bpf_filter, display_filter, max_packets, max_seconds, finished_at, packets, text, error`。`text` は、チェーンでは 200 KiB (UTF-8) で切り、切ったら `textCut` が真。`max_packets` と `max_seconds` は数の文字列。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `target is required`、`target must be a valid …` | 0 | 相手が無いか、形が違う | 要求を直す |
| 400 `adapter_index must be a number` | 0 | 数でない | 同じ |
| `CHAIN_BUSY` | 1 | 前の読み取りの間 | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 控えがある | `succeeded`、`cached: true` |
| 5 秒読む | 1 秒で `pending`、5 秒で push |
| `tshark` が無い | `capture` と根が `failed`、`tshark-missing` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 読み終わるまで (最大 17 秒) 答えない。`200 { item, cached }`。`tshark` が無くても 200 で、`item.error` に理由を入れる |
| 今の相手 | `/ui/userapps/packets` |
| 変わること | 1 秒で始まったことが分かり、失敗は `failed` で届く |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |
