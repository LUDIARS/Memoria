# domain — ドメイン辞書の API

見たサイトのドメインごとに、何のサイトかを LLM が書いた辞書。利用者が手で直せる。仕組みは [feature/domain-catalog.md](../feature/domain-catalog.md)、
表は [data/page.md](../data/page.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`既知の端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

path の `domain` は、小文字に直して使う。ドメインの形かは確かめない。

### ドメインの形

| 項目 | 型 | 内容 |
|---|---|---|
| `domain` | 文字列 | 番号の代わりになる名前 |
| `title`、`site_name`、`description`、`can_do`、`kind`、`notes` | 文字列か `null` | `title` は取ったページの題名、`notes` は利用者の覚え書き、残りは分類の結果か利用者の書いた文 |
| `status`、`error` | 文字列、文字列か `null` | [状態](#状態) |
| `user_edited` | 0 か 1 | 1 なら、分類し直しても `site_name`、`description`、`can_do`、`kind` を変えない |
| `domain_private` | 0 か 1 | 1 なら、日記に出さない |
| `fetched_at` | 文字列か `null` | 最後に分類が終わった時刻。失敗でも書く |

### 状態

| `status` | 意味 | 埋まる項目 |
|---|---|---|
| `pending` | 行を作った。まだ一度も分類が終わっていない | `domain` だけ |
| `done` | 分類した | `site_name`、`description`、`can_do`、`kind` |
| `error` | ページが取れないか、LLM が失敗した | `error` |

| 現在状態 | 操作・事前条件 | 処理と副作用 | 遷移先 | 応答・エラー | 再実行・復旧 |
|---|---|---|---|---|---|
| 無し | [ページを開いた知らせ](visit.md#accessrecord) | 行を作り、分類を裏で積む | `pending` → `done` か `error` | - | 行があれば積まない |
| どれでも | [足す](#domainadd)、[分類し直す](#domainclassify) | 分類を積む。行があれば、終わるまで今の `status` のまま | `done` か `error` | `queued: true` | 可。重ねると、もう一度分類する |
| どれでも | [手で直す](#domainupdate) | 項目を書き、`user_edited` を 1 にする | 変更なし | 行 | 可 |
| `pending` | 本体が再起動 | 起動のときに、新しい順に 20 件まで積み直す | `done` か `error` | - | 残りは、次の起動か、分類し直す |
| どれでも | [消す](#domaindelete) | 行を消す。待っている分類は動くが、書く先が無い | 無し | `ok: true` | 可 |

## domain.list

`GET /api/domains`。単発、副作用なし。ドメインを、今日、7 日、の順に多く見たものから 500 件まで返す。続きは読めない。

要求の query は `q` (任意)。`domain`、`site_name`、`description`、`can_do` の部分一致。`kind` での絞り込みは無い。

応答は `items[]`。一件は[ドメインの形](#ドメインの形)と、見た回数の `visits_today`、`visits_week`、`visits_total`。
回数は、[最後に見た日](visit.md#worklogbrowsingread)がその期間にあるページの、これまでの合計になる。ポートの付いた URL の回数は入らない。

## domain.read

`GET /api/domains/{domain}`。単発、副作用なし。応答は[ドメインの形](#ドメインの形)。無ければ `404 not found`。

## domain.add

ドメインを辞書に足して分類する。もうあれば、分類し直す。

| 項目 | 内容 |
|---|---|
| 口 | `POST /api/domains/from-url`。[チェーン](chain.md) |
| 副作用 | 行を作り、分類の結果を書く。そのドメインの先頭のページを取り、LLM を呼ぶ |
| 要求 | `url` (文字列、必須)。`http://` か `https://` で始まる URL か、`example.com` のような名前 |

木、単位、期限、応答は [domain.classify](#domainclassify) と同じで、根の名前だけが `domain-add` になる。

| 入力・状況 | 期待結果 |
|---|---|
| `https://Example.com/a?b=1` | `example.com` を分類する |
| `example.com?b=1` のように、`/` の前に記号がある名前 | 記号も名前に入った行ができ、分類は失敗する |

| 切り替え | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、`201` で `domain`、`queued: true`、もうあったかの `duplicate` をすぐ返す。断るときは `400 url required`、`400 url or hostname required`、`400 invalid url: Invalid URL`、`400 localhost / loopback はスキップされます` |
| 今の相手 | 画面 (`ui/domains/screens.cpp`) |
| 変わったこと | チェーンでは、分類の結果と失敗が届く |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## domain.classify

ドメイン一つを分類し直す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、一つのドメインの分類をやり直させ、結果を見せる |
| 口 | `POST /api/domains/{domain}/regenerate`。[チェーン](chain.md) |
| 副作用 | 行の分類を書き替える。行が無ければ作る。先頭のページを取り、LLM を呼ぶ |
| `timeoutMs` | 620000。一件の 75 秒 × 8 (前の 7 つを待つ分を含む) に、保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | [domain.add](#domainadd) と合わせて 1 つずつ動かし、待ちは 7 つまで。超えたら `CHAIN_BUSY`。同じドメインは 1 つで、二つ目は[相乗り](common.md#相乗り)する |

要求は path の `domain` だけ。本文は読まない。

```text
domain-classify
├─ home-page                    先頭のページを取る
└─ describe    after home-page  何のサイトかを書く (LLM)
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `home-page` | - | 必須 | `title:文字列, httpStatus:整数` | `page-unavailable` (再試行可、`none`)、`not-html` (再試行不可、`none`) | `https://<domain>/` | 数秒、上限 15 秒 |
| `describe` | `home-page` | 必須 | `siteName:文字列, kind:文字列` | `llm-failed` (再試行可、`none`) | LLM (`domain_classify`) | 上限 60 秒 |

- 深さは 2、単位は 3。
- 自動で積んだ分も、同じ列で 1 つに数える。取り消したときに分類待ちの行なら、`error` (「分類を取り消しました」) にする。
- 失敗したときは、`status` と `error` と `fetched_at` だけを書き、前の分類を残す。
- 利用者が直した行では、`title`、`status`、`error`、`fetched_at` だけが変わる。
- 成功の `data` は、書いた後の[ドメインの形](#ドメインの形)。`pending` の間は入れない。根の失敗は `child-failed`。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | この端末のドメイン (`localhost` など)、読めない `url` | 要求を直す |
| `CHAIN_BUSY` | 1 | 待ちが 7 つを超えた | 時間を置いて、同じ要求を出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| ページも LLM も速い | `succeeded` の応答一つ |
| ふだんのサイト | 1 秒で `pending`。`home-page`、`describe` の順に push が届く |
| サイトが 404 を返す | `home-page` は `failed`、`describe` は `skipped`、根は `failed`。前の分類は残る |

| 切り替え | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、`{ "queued": true }` をすぐ返す。この端末のドメインは `400 skipped domain` |
| 今の相手 | 画面 (`ui/domains/screens.cpp`、`ui/worklog/browsing_view.cpp`) |
| 変わったこと | チェーンでは、終わりと失敗が届く。取り消せる |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## domain.visited.classify

閲覧の記録にあるドメインを、まとめて分類する。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、まだ辞書に無いドメインを一度に足す |
| 口 | `POST /api/domains/recatalog-all`。[チェーン](chain.md) |
| 副作用 | [domain.classify](#domainclassify) を、ドメインの数だけ行う |
| `timeoutMs` | 7600000。10 件の束 (750 秒) を 2 つずつ、10 回動かす 7500 秒に、読み書きの分を足した |
| `durable` | `true` |
| 同時に進める数 | 全体で 1 つ。二つ目は[相乗り](common.md#相乗り)する。一件ずつの分類とは別に動かす |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `force` | 真偽 | 任意 | `true` なら、もう辞書にあるドメインも分類し直す。既定 `false` |

```text
domain-sweep
├─ scan                              閲覧の記録からドメインを集める
└─ sites       after scan            束をまとめるだけ
   └─ site-batch   key=b1, b2, …     10 件ずつ分類する (LLM)   並列
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `scan` | - | 必須 | `scannedUrls:整数, uniqueDomains:整数, skippedExisting:整数, skippedHost:整数, remaining:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |
| `sites` | `scan` | 必須 | なし。子をまとめるだけ | `unit-limit` | 自分 | 子による |
| `site-batch` × 10 件ごと (20 まで) | - | 任意 | `done:整数, failed:整数` | `storage-failed` (再試行可、`partial`) | 対象のサイトと LLM (`domain_classify`) | 上限 750 秒 |

- 深さは 3、単位は最大 23。一度に 200 件まで。残りの数を `remaining` に入れ、呼び出し元がもう一度頼む。
- 一件の失敗は束の失敗にせず、`failed` に数える。理由は、その行の `error` に残る。
- 初めて見たドメインで LLM だけが失敗したときは、ページから読めた `title` と `description` を行に残す。
- 成功の `data` は `scan` の結果と、`done`、`failed` の合計。`pending` の間は入れない。
- 拒否の `code` は無い。

| 入力・状況 | 期待結果 |
|---|---|
| 新しいドメインが無い | `succeeded` の応答一つ。`done` は 0 |
| 25 件ある | 1 秒で `pending`。`scan` の結果の後、束が 3 つできて、終わった順に push が届く |
| LLM が使えない | 束は `succeeded` で `failed` が増える。行の `status` は `error` |

| 切り替え | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、列に積んで `scanned_urls`、`unique_domains`、`queued`、`skipped_existing`、`skipped_host`、`queue_depth`、`force` をすぐ返す。件数の上限は無い |
| 今の相手 | 画面 (`ui/domains/screens.cpp`)。`force: false` だけを送り、件数を見せて終わる |
| 変わったこと | チェーンでは、進み具合と失敗の数が届く。一度に 200 件までになる |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## domain.update

`PATCH /api/domains/{domain}`。単発、副作用あり。来た項目だけを書き、以後は分類で上書きされないようにする。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `site_name`、`description`、`can_do`、`kind`、`notes` | 文字列か `null` | 任意 | 長さの上限は無い |
| `domain_private` | 真偽か 0 か 1 | 任意 | ほかの値は無いものとして扱う |

応答は書いた後の[ドメインの形](#ドメインの形)。書ける項目が一つも無ければ、何も変えない。無ければ `404 not found`。

| 入力・状況 | 期待結果 |
|---|---|
| `{"domain_private":true}` だけを送る | `user_edited` も 1 になり、以後の分類では `site_name` などが埋まらない |

`user_edited` を 0 に戻す口は無い。戻すには、消して足し直す。

## domain.delete

`DELETE /api/domains/{domain}`。単発、副作用あり。応答は `{ "ok": true }`。無くても `ok` になる。
閲覧の記録は消えない。同じサイトを開くと、また行ができて分類される。
