# 通信の記録 (packet-monitor)

## 概要

この PC がどこと通信しているかを、宛先とプロセスごとにまとめて見せる。
パケットを取るのは外の道具 (PacketMonitor) で、Memoria はその記録と、OS のソケットの一覧を読むだけ。

この文書は C++ 版 (`native/server/src/packet_monitor/`) の動きを書いたもの。

## ユースケース

- 見覚えのない宛先が、何のサービスで、どのプロセスから出ているかを確かめる
- 確かめ終えた宛先に印を付け、次から見分けられるようにする

## 画面 / 入口

🧩 ユーザーアプリ → 🛡 通信の記録。印を付けた宛先の一覧は 🗄 データベース → 🛡 既知エンドポイント。

## データ

SQLite のテーブルは使わない。

| もの | 場所 | 残る長さ |
|---|---|---|
| パケットの記録 (`meta.json`・`raw.tsv`) | 外の道具の置き場。下の順に探す | Memoria は読むだけ |
| 印を付けた宛先 | `<data>/packet-monitor-registered.json` | 消すまで |
| 逆引きした名前 | メモリ | 本体が終わるまで |
| 見た中身 (tshark の出力) | メモリ | 次にまとめを開くまで。ファイルには残さない |

置き場は `MEMORIA_PACKETMON_LOG_ROOT` → `E:\Document\Ars\PacketMonitor\logs` → 利用者のフォルダの `Document/Ars/PacketMonitor/logs` の順に、ある所を使う。どこにも無ければ、まとめは `available: false` と理由を返す。

## 宛先のまとめ

実装は `summary.cpp`・`capture_log.cpp`・`endpoint_groups.cpp`。

- 差し込み口ごとのフォルダを読み、通信の多い順に並べる。`meta.json` を読めないフォルダは飛ばす。
- `raw.tsv` は終わりの 32 MiB だけを読む。重ねて読まないよう、まとめは一度に 1 つずつ作る。
- 宛先は、通信から取れた名前 (TLS の SNI → HTTP の Host → DNS の問い合わせ) → 逆引きの名前 → 番地の順で、取れたものを鍵にして 1 行にまとめる。
- 分かりやすいサービス名は、内蔵の辞書 (`known_endpoints.cpp`) から引く。

## 逆引き

実装は `reverse_names.cpp`。

- 番地を OS の逆引き (`getnameinfo`) に渡して名前をもらう。IPv4 と IPv6 のどちらも同じ所を通る。名前が無ければ空にし、番地の文字を名前の代わりに返すことはしない。
- OS への問い合わせは途中で止められない。そこで最大 32 本のスレッドで聞き、決めた長さだけ待って、届かなかったものは空で返す。まとめでは 350 ms、`lookup-ptr` では `timeout_ms` (既定 3,000、100〜5,000) だけ待つ。
- 答えは、時間切れだったものも含めて覚える。順番が回ってこなかったものは覚えず、次に聞かれたときに引く。`force: true` なら覚えているものも引き直す。

## プロセスとの突き合わせ

実装は `process_traffic.hpp`・`system_connections.cpp`。

- いまの TCP のソケットの一覧 (待ち受けだけのものは除く) と、Sysmon の「繋いだ」記録 (Event 3) を、プロセスの名前ごとに数える。UDP のソケットの一覧には相手が書かれていないので読まない。
- どちらから繋いだかは Sysmon の記録に従う。書かれていなければ、ポートの番号から推し量る (49152 以上は、自分から繋ぐときに使う番号とみなす)。
- 画面が続けて聞いてもそのたびに読まないよう、同じ長さ (分) の問い合わせには 30 秒のあいだ同じ答えを返す。長さは 1〜60 分に収める。
- Sysmon の記録を読めなければ、ソケットの一覧だけで数え、理由を `reason` に入れる。
- 読めるのは Windows だけ。ほかの OS では空の一覧になる。

## 印を付けた宛先

実装は `registered_endpoints.cpp`。

- 鍵 (`key`)・メモ (`note`)・付けた時刻 (`added_at`) を JSON のファイルに残す。同じ鍵で足すと置き換わる。一覧は名前の順。
- 足す・消すたびに、一時ファイルに書いてから名前を付け替える。途中で落ちても、前の中身が残る。
- 書けなかったときは警告を記録に残し、要求には成功を返す。この場合、印は本体が終わるまでしか残らない。

## LLM による推し量り

実装は `identification.cpp`。

宛先かプロセスについて、画面にある観測の情報を LLM に渡し、JSON の返事を読む。待ち行列に並べて 1 つずつ動かし、90 秒で打ち切る。
返事が JSON として読めなければ、宛先の名前は `Unknown` にする。

## 中身を見る

実装は `inspection.cpp`。

- tshark を短い間だけ動かし、1 つの宛先とのやりとりを文字にして返す。`MEMORIA_TSHARK_BIN` → Wireshark の決まった置き場 → PATH の順に探す。
- 宛先は tshark の式に混ぜるので、IPv4・IPv6 の番地かホスト名の形のものだけを通す。ほかは 400。
- 件数は 1〜200 (既定 30)、長さは 1〜15 秒 (既定 5) に収める。出力は 256 Ki 文字で切る。

## API

| 口 | 働き |
|---|---|
| `GET /api/packet-monitor/summary` | 宛先のまとめ。`since_minutes`・`top_n`・`resolve_ptr=0` |
| `GET /api/packet-monitor/processes` | プロセスごとの通信。`since_minutes`・`top_n`・`per_proc_top` |
| `GET /api/packet-monitor/well-known` | 内蔵の辞書 |
| `GET`・`POST /api/packet-monitor/registered`、`DELETE …/registered/{key}` | 印を付けた宛先 |
| `POST /api/packet-monitor/lookup-ptr` | 逆引き。1 回に 20 個まで |
| `POST /api/packet-monitor/identify-with-ai`・`identify-process` | LLM による推し量り |
| `POST /api/packet-monitor/inspect` | 中身を見る |

## シェア可能か

🏠 local-only。Hub に出す経路は無い。

## プライバシー観点

- 通信先と実行ファイルの場所が分かるので、機微度が高い。
- LLM へ送るのは、利用者が推し量りを頼んだ宛先かプロセスの、観測の情報だけ。見た中身 (tshark の出力) は送らない。
- 逆引きでは、通信した相手の番地が DNS へ出る。`resolve_ptr=0` なら、まとめでは引かない。
