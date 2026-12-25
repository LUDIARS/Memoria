# briefing — 定期の知らせの API

運行、天気、空気、ニュース、タスク、防災を一つの文にまとめ、Discord と Hora へ送る。
仕組みと設定の名前は [feature/briefing-push.md](../feature/briefing-push.md) にある。
決まった間隔の投稿は本体の中で動き、この文書の口を通らない。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) |
| 使う相手 | リポの中に、呼ぶ側は無い。設定を変えた後に、人が `curl` などで確かめる口 |
| `waitMs` | 1000 |
| 同時に進める数 | 口ごとに書く |

要求の項目は無い。どの節を載せるかは、設定で決まる。

## briefing.report.preview

送らずに、いま送るとしたらどうなるかを返す。

| 項目 | 内容 |
|---|---|
| 目的 | 設定した路線や地域が合っているかを確かめる |
| 口 | `GET /api/briefing/preview`。`ctx` を付けるときは、本文を送れるように同じ path の `POST`。チェーン |
| 副作用 | なし |
| `timeoutMs` | 35000。いちばん長いタスクの 30 秒に、まとめる分を足した |
| `durable` | `false` |
| 同時に進める数 | 1 つ。二つ目は[相乗り](common.md#相乗り)する |

### 節のチェーンの形

```text
briefing-preview
├─ trains          運行情報             ┐
├─ weather         3 時間と今の天気     │
├─ environment     空気質と紫外線       │ 並列
├─ news            取り込んだ記事       │
├─ tasks           todo と doing        │
└─ disasters       警報と地震           ┘
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `trains` | - | 任意 | `sections[]:key・heading・lines[]` | `source-unavailable` (再試行可、`none`) | 鉄道の遅延の API | 1 秒、上限 10 秒 |
| `weather` | - | 任意 | 同上。節は 2 つ | 同上 | Open-Meteo | 1 秒、上限 15 秒 |
| `environment` | - | 任意 | 同上 | 同上 | Open-Meteo の空気質 | 1 秒、上限 12 秒 |
| `news` | - | 任意 | 同上 | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |
| `tasks` | - | 任意 | 同上 | `actio-unavailable` (再試行可、`none`) | `actio` の `GET /api/tasks` を 2 回 | 1 秒、上限 30 秒 |
| `disasters` | - | 任意 | 同上 | `source-unavailable` (再試行可、`none`) | 気象庁、P2P 地震情報 | 1 秒、上限 24 秒 |

深さは 2、単位は最大 7。設定で切った節は、単位を足さない。失敗した節も、理由の一行を持って文に残る。

### 節の応答とエラー

成功の `data` は次の形。`pending` の間は入れない。

| 応答 | 型 | 内容 |
|---|---|---|
| `generatedAt` | 文字列 | UTC の ISO |
| `blocks[]` | 配列 | `key`、`heading`、`lines[]`。上の順。天気は `weather_3h` と `weather_now` の 2 つで、取れなければ `weather` の 1 つ |
| `discord[]` | 文字列の配列 | Discord に送る文。1 通 1900 字までに分ける |
| `hora` | 文字列 | Hora に送る、飾りの無い文 |

拒否の `code` は無い。

| 入力・状況 | 期待結果 |
|---|---|
| 全部の相手が 1 秒以内に答える | `succeeded` の応答一つ |
| 気象庁が遅い | 1 秒で `pending`。ほかの節の結果が先に届き、push で終端が届く |
| 天気が取れない | `weather` は `failed`、根は `succeeded`。`blocks` に、失敗した理由の一行が入る |

切り替え: `GET` は、全部の節が揃うまで答えず、`200` で上の `data` を返す。`ctx` の無い `POST` は、口が無いときと同じ `404`。

## briefing.report.send

いまの材料で文を作り、すぐに送る。入り切りの設定と時間帯は見ない。

| 項目 | 内容 |
|---|---|
| 目的 | 送り先につながるかを確かめる |
| 口 | `POST /api/briefing/test`。チェーン |
| 副作用 | Discord の `#briefing` の前の投稿を書き替えるか、消して送り直す。Hora にも文を送る |
| `timeoutMs` | 160000。節の 30 秒と、送る 120 秒に、まとめる分を足した |
| `durable` | `true` |
| 同時に進める数 | 1 つ。決まった間隔の投稿と合わせて数える。二つ目は[相乗り](common.md#相乗り)する |

```text
briefing-send
├─ sections                       briefing.report.preview と同じ子を持つ
└─ delivery     after sections    送る
   ├─ discord                     #briefing   ┐ 並列
   └─ hora                        Hora        ┘
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `sections` | - | 必須 | `sections:整数` | なし。節が全部失敗しても `succeeded` | [節の表](#節のチェーンの形)と同じ | 上限 30 秒 |
| `delivery` | `sections` | 必須 | なし。子をまとめるだけ | なし | 自分 | 子による |
| `discord` | - | 任意 | `parts:整数` | `discord-unavailable` (再試行可、`partial`) | Discord の API | 1 秒、上限 120 秒 |
| `hora` | - | 任意 | なし。届いたかどうかだけ | `hora-unavailable` (再試行可、`unknown`) | Hora | 1 秒、上限 8 秒 |

深さは 3、単位は最大 11。送らない設定の相手と、つながっていない Discord は、単位を足さない。

成功の `data` は `sections` (節の数)、`discordPosted`、`horaPosted`。拒否の `code` は無い。

| 入力・状況 | 期待結果 |
|---|---|
| 節も送り先も 1 秒以内に答える | `succeeded` の応答一つ |
| ふだん | 1 秒で `pending`。`discord` と `hora` が終わると push で終端が届く |
| Hora が動いていない | `hora` は `failed`、根は `succeeded`。`horaPosted: false` |

| 切り替え | 内容 |
|---|---|
| 今の口 | 同じ path。終わるまで答えず、`200` で上の `data` と `ok: true` を返す。どこにも届かなくても `ok` は `true` なので、`discordPosted` と `horaPosted` を見る |
| `ctx` が無いときの時間 | Discord の送りすぎの制限に当たると、1 回の待ちが最長 15 分になる。全体の上限は無い |
| 変わること | 送り先ごとの失敗が届く。決まった間隔の投稿と重ならない |
| 並べて動かす間 | 呼ぶ側が無いので、残さない |

## C++ の版に無い口

無い。TS の版の口は、全部ある。
