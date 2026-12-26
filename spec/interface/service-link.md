# service-link — ほかのサービスを呼ぶ接続

AIFormat の[サービス間 transport](https://github.com/LUDIARS/AIFormat/blob/main/protocol/service-transport.md) で、Memoria がほかのサービスを呼ぶ。
運ぶ部品は [Celeritas](https://github.com/LUDIARS/Celeritas) で、同じ PC では共有メモリ、別の PC では `wss` を使う。C++ の版だけにあり、正本は `native/server/src/service_link/`。

**設定しなければ開かない。** 開いても、HTTP の口の動きは変わらない。今は、Memoria が呼ばれる口は無く、待ち受けもしない。

## 設定

`memoria-server` が、起動のときに環境変数 (`.env.secrets` でもよい) から読む。`MEMORIA_SERVICE_LINK=1` なのに、足りないものか形の違うものがあれば、起動しない。

| 名前 | 必須 | 内容 |
|---|---|---|
| `MEMORIA_SERVICE_LINK` | - | `1` で開く。`0` か無しなら閉じたまま |
| `MEMORIA_SERVICE_LINK_KEY` | 必須 | Memoria の Ed25519 の秘密鍵 (PEM。改行は `\n` でもよい)。機密 |
| `MEMORIA_SERVICE_LINK_CERNERE_KEYS` | 必須 | Cernere の公開鍵の指紋 (SHA-256、小文字の hex 64 桁)。鍵を替える間だけ、`,` で 2 つ書ける |
| `MEMORIA_CERNERE_CLIENT_ID`、`MEMORIA_CERNERE_CLIENT_SECRET` | 必須 | Cernere に登録した Memoria の資格。後のほうは機密 |
| `MEMORIA_SERVICE_LINK_CERNERE_URL` | 任意 | Cernere が別の PC にあるときの `wss://` の URL |
| `MEMORIA_SERVICE_LINK_CONCORDIA_URL` | 任意 | Concordia が別の PC にあるときの `wss://` の URL |

- 秘密鍵と client secret は、読んだら自分の環境から消し、起こす CLI へ渡さない。
- 証明書は、起動のたびに秘密鍵から作る。相手は公開鍵の指紋だけを見る。Memoria の指紋は、起動の記録の `[service-link]` の行に出る。

## 相手の確かめ方

Cernere の[サービス間の接続の API](https://github.com/LUDIARS/Cernere/blob/main/spec/interface/service-link.md) に従う。

1. つなぐ相手の一覧を Cernere から受け取り、変わるたびに、張ってある接続を見直す。一覧に無い鍵の相手とはつながない。
2. 呼ぶための資格を、相手ごとに Cernere から受け取る。相手に断られたら捨て、取り直して一度だけやり直す。

Cernere につながらなくても Memoria は起動し、つながるまで試し続ける。

## 呼ぶ操作

| 相手 | 操作 | 使う所 |
|---|---|---|
| `concordia` | `0x0c01` `delegation.submit`、`0x0c02` `delegation.watch`、`0x0c04` `delegation.withdraw` | [作業の委託](agent.md#concordia-への委託) |

## テスト

| 入力・状況 | 期待結果 |
|---|---|
| 何も設定しない | 接続を開かず、今までどおり動く |
| `MEMORIA_SERVICE_LINK=1` だけ | 足りない名前を記録に残して、起動しない |
| 委託を頼み、受け手が終える | 行が `done` になり、チェーンが `succeeded` になる |
| 初めの資格が断られる | 取り直して、頼みが通る |
