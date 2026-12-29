# service-link — ほかのサービスとの接続

AIFormat の[サービス間 transport](https://github.com/LUDIARS/AIFormat/blob/main/protocol/service-transport.md) で、Memoria とほかのサービスが呼び合う。
運ぶ部品は [Celeritas](https://github.com/LUDIARS/Celeritas) で、同じ PC では OS の管 (Windows は名前付きパイプ)、別の PC では `wss` を使う。
wire の版は 4 (`ludiars-service/4`)。前の版の相手とはつながらないので、つなぐサービスは同じ版にそろえる。
C++ の版だけにあり、正本は `native/server/src/service_link/`。

**設定しなければ開かない。** 開いても、HTTP の口の動きは変わらない。受けるのは同じ PC からの接続だけで、別の PC からは受けない。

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

3. 呼ばれたときは、要求ごとに、資格の署名、期限、宛先、呼ぶ側、接続の鍵、登録の世代を確かめる。合わなければ `MEMORIA_UNAUTHENTICATED`。
4. 呼んだサービスに、操作の要る権限があるかを、一覧の `scopes` で見る。無ければ `MEMORIA_FORBIDDEN`。

利用者の証明 (`subjectAuth`) の付いた要求は、どの操作でも `MEMORIA_UNAUTHENTICATED` で断る。
Cernere につながらなくても Memoria は起動し、つながるまで試し続ける。一覧を一度も受け取っていない間は、Cernere のほかとはつながらない。

## 呼ぶ操作

| 相手 | 操作 | 使う所 |
|---|---|---|
| `concordia` | `0x0c01` `delegation.submit`、`0x0c02` `delegation.watch`、`0x0c04` `delegation.withdraw` | [作業の委託](agent.md#concordia-への委託) |

## 呼ばれる操作

契約の番号は `0x0e`、`contractVersion` は 1。どれも一度だけ答える操作で、チェーンではない。正本は `native/server/src/service_link/` の `writings.cpp` と `notices.cpp`。
項目の名前と値域、書き方は、横に書いた HTTP の口と同じで、同じ関数を使う。HTTP の口はそのまま残す。

| 番号 | 操作 | 要る権限 | `params` (どれも文字列) | 応答 | 同時に進める数 |
|---|---|---|---|---|---|
| `0x0e01` | [`diary.section.read`](diary.md#diarysectionread) | `diary:read` | `date`、`source` | [外部節](diary.md#外部節の形) | 8 |
| `0x0e02` | [`diary.section.put`](diary.md#diarysectionput) | `diary:write` | `date`、`source`、`title`、`markdown` | 書いた後の外部節 | 8 |
| `0x0e03` | [`note.import.text`](note.md#noteimporttext) | `note:write` | `external_id`、`title`、`markdown`、`source` | `note: { id }`、`url`、`external_id`、`created` | 2 |
| `0x0e04` | [`ai.article.import`](ai-hub.md#aiarticleimport) | `article:write` | `key`、`title`、`body_md`、`source_url` | `id` (整数)、`created` (真偽) | 8 |
| `0x0e05` | [`notification.send`](notifications.md#ほかのサービスから) | `notification:write` | 必須は `title`、`source`、`request_id`。任意は `body`、`url`、`tag`、`event`、`task_id` | `state`。送り終えていれば `sent`、`revoked` (整数) も | 8 |

- 使う相手は、`0x0e05` は `actio`、ほかは `concordia` を見込む。どのサービスに許すかは、Cernere の登録の権限で決める。
- `waitMs` は 1000。`note.import.text` だけは、Tabula を 9 秒まで待つので 10000。
- **どれも、答えが届かなければ同じ要求をそのまま送り直してよい。** 節は日付と `source` に、ノートは `external_id` に、記事は `key` に、知らせは `request_id` に一つで、増えない。
  節は後から来た中身で置き換わる。ノートと記事は、2 回目の中身が違っても書き換えず、`created` が偽の答えを返す。
- 知らない key、足りない必須の key、文字列でない値は断る。要求の全体は 1 MiB (1,048,571 バイト) に収める。長いものは、部品が分けて運ぶ。超える記事は HTTP の口で送る。

| `code` | 名前 | `retryable` | 条件 | 復旧 |
|---|---|---|---|---|
| `0x0e01` | `MEMORIA_VERSION_UNSUPPORTED` | 0 | `contractVersion` が 1 でない | 部品を上げる |
| `0x0e02` | `MEMORIA_UNAUTHENTICATED` | 0 | 資格を確かめられない、利用者の証明が付いている | 資格を取り直して、一度だけやり直す |
| `0x0e03` | `MEMORIA_FORBIDDEN` | 0 | 権限が無い | Cernere の登録を見直す |
| `0x0e04` | `MEMORIA_INVALID_ARGUMENT` | 0 | 項目が違う、長すぎる。`message` は HTTP の口の `error` と同じ文 | 要求を直す |
| `0x0e05` | `MEMORIA_BUSY` | 1 | 同時に進める数を超えた | 時間を置く |
| `0x0e06` | `MEMORIA_UNAVAILABLE` | 1 | 中の失敗、本体が止まる途中 | 時間を置いて送り直す |
| `0x0e07` | `MEMORIA_NOT_FOUND` | 0 | 節が無い | - |
| `0x0e08` | `MEMORIA_TABULA_UNAVAILABLE` | 1 | Tabula が答えない、断った | 時間を置いて送り直す |

## テスト

| 入力・状況 | 期待結果 |
|---|---|
| 何も設定しない | 接続を開かず、今までどおり動く |
| `MEMORIA_SERVICE_LINK=1` だけ | 足りない名前を記録に残して、起動しない |
| 委託を頼み、受け手が終える | 行が `done` になり、チェーンが `succeeded` になる |
| 初めの資格が断られる | 取り直して、頼みが通る |
| 見守りの途中で、委託の相手が起き直す | 続きを受け取って、`succeeded` になる |
| 200 KiB の節を同時に 4 つ置いて読む | どれも、置いたとおりに読める |
| 同じ節、ノート、記事を 2 回送る | どちらも成功し、一つのまま |
| 同じノートを同時に 2 つ送る | Tabula の文書は一つ。`created` が真の答えも一つ |
| 同じ `request_id` の知らせを 2 回送る | 端末へは一度だけ送り、2 回目は今の姿を答える |
| `diary:read` だけの相手が節を書く | `MEMORIA_FORBIDDEN`。何も書かない |
