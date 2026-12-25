# dev-throughput — 開発量の API

1 日ごとの、マージした PR、コミット、足したコードの行数を持つ。数え方は [feature/dev-throughput.md](../feature/dev-throughput.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

1 日は日本時間の 0 時から 24 時まで。

## throughput.day.list

`GET /api/dev-throughput`。単発、副作用なし。今日から前へ、新しい順に返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `days` | 数 | 任意 | 既定 30、最大 90。1 より小さいか読めなければ 30 |

| 応答 | 型 | 内容 |
|---|---|---|
| `days[]` | 配列 | 1 日に一つ。集めていない日も入る |
| `days[].day` | 文字列 | `YYYY-MM-DD` |
| `days[].rvMerged` | 整数か `null` | Revisor でマージした数。その日の行が無ければ `null`。Revisor に届かず、コミットだけを集めた日は `0` になる |
| `days[].rvByRepo` | オブジェクト | `owner/name` ごとの数 |
| `days[].commits`、`days[].codeAdditions` | 整数か `null` | まだ数えていなければ `null` |
| `sync` | オブジェクト | [集計の様子](#集計の様子) |

集めるのは直近 30 日。`days=90` でそれより前の日に値があるのは、その日が直近だった頃に集めたものだけになる。

| 入力・状況 | 期待結果 |
|---|---|
| `days=0` | 30 日分 |
| 一度も集めていない | 30 日分の `null` |

### 集計の様子

| 項目 | 型 | 内容 |
|---|---|---|
| `running` | 真偽 | 動いているか |
| `lastStartedAt`、`lastFinishedAt` | 文字列か `null` | UTC の ISO。本体が起動してからのもの |
| `lastError` | 文字列か `null` | 前の回の失敗を ` / ` でつないだ文。無ければ `null` |

## throughput.day.collect

直近 30 日を集め直す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面の「今すぐ集計」が、1 時間ごとの集計を待たずに動かす |
| 口 | `POST /api/dev-throughput/sync`。チェーン |
| 副作用 | 日ごとの行を書き替える。数えたコミットの行数を覚える。Revisor と GitHub を呼ぶ |
| `timeoutMs` | 3500000。コミット 700 秒と、コードの 3 束の 900 秒ずつに、まとめる分を足した |
| `durable` | `true`。覚えた行数があるので、次は続きから数える |
| 同時に進める数 | 1 つ。1 時間ごとの集計と合わせて数える。二つ目は[相乗り](common.md#相乗り)する |

要求の本文は読まない。

### チェーンの形

```text
dev-throughput
├─ merges                          マージした PR
└─ github                          merges の後に始める。merges が失敗しても進む
   ├─ commits                      日ごとのコミットの数
   └─ code-lines × 束の数 (3)      足したコードの行数。after commits、束は順に
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `merges` | - | 任意 | `merged:整数` | `revisor-unavailable` (再試行可、`none`) | `revisor` の `GET /v1/local-prs` | 1 秒、上限 30 秒 |
| `github` | - | 任意 | なし。子をまとめるだけ | `child-failed` | 自分 | 子による |
| `commits` | - | 必須 | `days:整数, failedDays:文字列[]` | `github-limited` (再試行可、`partial`)。数えられない日があっても、`failedDays` に入れて進む | GitHub の検索 | 1 日 2.5 秒の間を置く。上限 700 秒 |
| `code-lines` (`key` は束の番号、1 束 10 日まで) | 前の束か `commits` | 任意 | `days:整数, failedDays:文字列[]` | `github-limited` (再試行可、`partial`)、`github-unavailable` (再試行可、`none`)。束のどの日も数えられないとき | GitHub の検索と、コミットの詳細 | 上限 900 秒 |

- 深さは 3、単位は最大 7。GitHub の検索は 1 分に 30 回までなので、束は順に動かす。
- 聞き直すのは、今日と昨日、まだ数えていない日だけ。GitHub の制限に当たったら、`github` は `failed` で終わり、残りの束は足さない。根は `succeeded` で、理由が `errors[]` に入る。
- 1 日の途中で時間切れになっても、数え終わったコミットの行数は残る。

### 応答とエラー

成功の `data` は `days` (コミットを数えた日の数) と `errors[]`。拒否の `code` は無い。

| 入力・状況 | 期待結果 |
|---|---|
| 数える日が今日と昨日だけで、相手がすぐ答える | 規定時間内に終われば `succeeded` の応答一つ。間を置くので、ふだんは `pending` になる |
| ふだん | 1 秒で `pending`。`merges` が先に終わり、`code-lines` の後に push で終端が届く |
| Revisor に届かない | `merges` は `failed`、根は `succeeded`。コミットは書かれる |
| 動いている間にもう一度頼む | 新しく始めず、動いている仕事に相乗りする |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 同じ path。裏で始めて、`202` と [集計の様子](#集計の様子) をすぐ返す。もう動いていれば何もしない |
| 今の相手 | 画面 (`ui/dev_throughput/screens.cpp`)。`lastFinishedAt` が変わるまで読み直す |
| 今の時間 | 全体の上限は無い。1 日のコミットは 1000 件、1 件のファイルは 30 頁までで、1 回の取得が 20 秒まで |
| 変わること | 相手ごとの失敗と、途中の結果が届く |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## C++ の版に無い口

無い。TS の版の口は、全部ある。
