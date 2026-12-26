# chain — 長い仕事の進み具合と結果

一覧で `チェーン` と書いた口は、[ステートフルプロセスチェーン](https://github.com/LUDIARS/AIFormat/blob/main/protocol/stateful-process-chain.md)でも始められる。
画面への運び方は AIFormat の [`chain-carriage.md`](https://github.com/LUDIARS/AIFormat/blob/main/protocol/chain-carriage.md) に従い、ここには Memoria の決まりだけを書く。

| 項目 | 内容 |
|---|---|
| 認証と認可 | 始める口は、その口の条件。読む口と取り消す口は[既知の端末](common.md#来てよい相手)だけに答える |
| 使う相手 | `browser` |
| 実装 | `native/server/src/chains/`。状態の決まりは Portus の `ChainHost` が持つ |

## 始める

今の口と同じ `POST` の path に、`ctx` を足した本文を送る。`ctx` が無ければ、今までの答えを返す。

```json
{ "ctx": { "chain": "<UUID v4>", "call": "1", "unitLimit": 256 }, "improve": "短く" }
```

本文がフォームの口 ([`meal.photo.create`](meal.md#mealphotocreate)) では、フォームの項目 `ctx` に、上の `ctx` の中身の JSON を入れる。

- 規定時間 (`waitMs`、最長でも口に書いた値) の中で終われば全部、終わらなければ途中の姿を `200` で返す。
- 応答が届かなかったら、同じ `chain` で出し直す。仕事は増えない。path の値か項目が違えば `409 CHAIN_CONFLICT`。
- 小数、2^53 を超える整数、二度出る項目は `400 CHAIN_INVALID_ARGUMENT`。
- 答えを待っている要求が 8 つあると、次の要求には待たずに途中の姿を返す。死活の口を待たせないためである。

## chain.read

`GET /api/chains/{chain}/{call}?afterSeq=<整数>`。副作用なし。`afterSeq` より後に変わった単位と、今の状態を返す。

| 状況 | 答え |
|---|---|
| 知らない `chain`。この端末だけの口で始めたものを、ほかの端末から読んだ | `404 CHAIN_NOT_FOUND` |
| 終わってから 1 時間を過ぎた | `410 CHAIN_GONE`。1 日を過ぎると `404` |

## chain.running

`GET /api/chains/running?operation=<根の名前>&target=<対象>`。今動いている仕事を、始めた人でなくても見られるようにする。
答えは `{ "chain": <文字列か null>, "call": <文字列か null> }`。

- `target` は、その操作の対象 (ドメイン、日付など) か、結果を書く行の番号 (ディグとワードクラウド)。省けば、その操作と同じ組でいちばん新しい仕事を見る。
- 誰かが見ているチェーンがあれば、その番号を返す。無ければ、見るためのチェーンを一つ作って返す。仕事は始めない。
- 動いていないとき、知らない操作、この端末だけの口の仕事をほかの端末から尋ねたときは、どちらも `null`。`operation` が無ければ `400`。

画面は、裏の仕事を待つ場所 (`data-chain`) にこの番号を付けて出し、`chain.read` で続きを受ける。進むか終わるかしたときだけ、その場所を取り直す。
つながらない間と、番号が `null` のときは、数秒ごとに取り直す。つながっている間も、黙って切れたときのために 60 秒に一度は取り直す。

## 画面の、時間のかかる操作

画面のボタン (`POST /ui/…`) と、開いた後に読み込む所は、頼みに `x-memoria-late-answer` を付ける。
1 秒で終わらなければ、画面の口は `202` と、終わりを知らせるチェーンの番号と、答えの番地 (`/ui/answers/{id}`) を返して手を離す。
画面は `chain.read` で終わりを待ち、答えを一度だけ取りに行く。答えは、そのまま待ったときと同じ画面か案内である。

- 答えは、できてから 10 分残す。一度渡すか、過ぎたら `404`。まだできていなければ、また `202`。
- 続きを受けられないときは、3 秒ごとに答えの番地を見る。
- ヘッダを付けない頼み (JS の動かない画面など) には、今までどおり、終わってから答える。

## chain.cancel

`POST /api/chains/{chain}/{call}/cancel`。本文は `{ "cancelId": "<文字列>", "reason": "<文字列>" }`。
答えは `disposition` (`requested`、`already-requested`、`already-terminal`)、`chainState`、`seq`。

- 列で待っている仕事は、すぐ `cancelled` になる。動いている仕事は、LLM と外の取得を打ち切ってから `cancelled` になる。
- [相乗り](common.md#相乗り)の相手がいるとき、今の口や時計から始まった仕事のときは、そのチェーンだけを閉じ、仕事は続ける。

## chain.push

[`/ws/locations`](visit.md#locationlivesubscribe) の接続に相乗りする。画面は、答えが `pending` なら `chain.read` を送り、続きを `chain.push` で受ける。
位置の知らせと混ざるので、`type` が `chain.` で始まるものだけを見る。知らない `chain.` の種別、答えを待っている番号の使い回しは、`1008` で切る。
画面が送れるメッセージは 4 KiB まで。

## 残すもの

- `durable` が `true` の操作は、進むたびに、データの置き場の `chains.db` へ書いてから答える。`memoria.db` には書かない。
- `chains.db` は、動いている一つの本体だけが開く。起動した本体は、ほかのデータに触る前にこれを開き、前の本体が終わるのを 10 秒まで待つ。
  それでも空かなければ、理由を記録に残し、何も変えずに終了コード 1 で終わる。本体が落ちれば、すぐ次が開ける。
  動いている間は、ほかの道具からは読むこともできない。中を見るときや写すときは、本体を止める。
- 再起動すると、途中のチェーンは `failed` (`interrupted`) で終わる。同じ `chain` を出し直しても、二度は動かない。
  仕事を積み直すかは、各領域の「状態と再起動」のとおり。積み直した仕事には、新しい `chain` で相乗りできる。
- 要求の中身は残さず、同じ要求かを比べる値だけを残す。結果は、終わってから 1 時間を過ぎた後も、最長 1 日は `chains.db` に残る。
- 失敗の理由の文は封筒に入れない。`error.kind` だけを返し、文は記録と、対象の行の `error` に残す。

## 失敗の種類

各領域の表にあるもののほかに、次が出る。

| `error.kind` | 意味 |
|---|---|
| `child-failed` | 必須の子が失敗した。理由は子の行にある |
| `interrupted` | 本体が終わったか、仕事が始まる前に捨てられた |
| `bad-result` | 結果が大きすぎるか、運べない値だった。直すのは Memoria の側 |

## 番号

`chains.db` と「同じ要求か」の比較に使う、本体の中だけの番号。使った番号は変えず、使い回さない。
サービス間 transport の番号とは別で、そちらは移すときに割り当てる。

| 番号 | 操作 |
|---|---|
| `0x1000` 〜 `0x17ff` | 日記、調査、AI、ブックマーク、本棚など |
| `0x1000` | [`diary.day.generate`](diary.md#diarydaygenerate) |
| `0x1001` | [`weekly.report.generate`](diary.md#weeklyreportgenerate) |
| `0x1002` | [`diary.github.test`](diary.md#diarygithubtest) |
| `0x1010` | [`dig.session.start`](dig.md#digsessionstart) |
| `0x1011`、`0x1012` | [`wordcloud.create`](dig.md#wordcloudcreate)、[`wordcloud.bookmark.create`](dig.md#wordcloudbookmarkcreate) |
| `0x1013` | [`wordcloud.word.check`](dig.md#wordcloudwordcheck) |
| `0x1020`、`0x1021` | [`ai.article.retag`](ai-hub.md#aiarticleretag)、[`ai.article.transcribe`](ai-hub.md#aiarticletranscribe) |
| `0x1022` | [`ai.seed.write`](ai-hub.md#aiseedwrite) |
| `0x1023` | [`ai.digest.generate`](ai-hub.md#aidigestgenerate) |
| `0x1024` | [`ai.advice.generate`](ai-hub.md#aiadvicegenerate) |
| `0x1030`、`0x1031` | [`bookmark.url.save`](bookmark.md#bookmarkurlsave)、[`bookmark.summary.generate`](bookmark.md#bookmarksummarygenerate) |
| `0x1032`、`0x1033` | [`visit.bookmark`](visit.md#visitbookmark)、[`dig.sources.save`](dig.md#digsourcessave) |
| `0x1034`、`0x1035` | [`domain.add`](domain.md#domainadd)、[`domain.classify`](domain.md#domainclassify) |
| `0x1036` | [`domain.visited.classify`](domain.md#domainvisitedclassify) |
| `0x1037` | [`application.classify`](activity.md#applicationclassify) |
| `0x1040`、`0x1041`、`0x1042` | [`book.bibliography.lookup`](books.md#bookbibliographylookup)、[`book.bibliography.fill`](books.md#bookbibliographyfill)、[`book.bibliography.backfill`](books.md#bookbibliographybackfill) |
| `0x1043`、`0x1044`、`0x1045` | [`book.release.check`](books.md#bookreleasecheck)、[`book.suggestion.refresh`](books.md#booksuggestionrefresh)、[`book.weekly.run`](books.md#bookweeklyrun) |
| `0x1046`、`0x1047` | [`briefing.report.preview`](briefing.md#briefingreportpreview)、[`briefing.report.send`](briefing.md#briefingreportsend) |
| `0x1048`、`0x1049` | [`discord.message.announce`](discord.md#discordmessageannounce)、[`discord.recommendation.post`](discord.md#discordrecommendationpost) |
| `0x1060`、`0x1061` | [`steam.snapshot.take`](activity.md#steamsnapshottake)、[`steam.name.resolve`](activity.md#steamnameresolve) |
| `0x1062`、`0x106a` | [`line.test.send`](line.md#linetestsend)、[`line.webhook.receive`](line.md#linewebhookreceive) |
| `0x1063`、`0x1064` | [`llm.usage.remaining.read`](llm-usage.md#llmusageremainingread)、[`llm.usage.sync.start`](llm-usage.md#llmusagesyncstart) |
| `0x1065` | [`throughput.day.collect`](dev-throughput.md#throughputdaycollect) |
| `0x1066` | [`location.place.resolve`](visit.md#locationplaceresolve) |
| `0x1067` | [`search.report.create`](clever-search.md#searchreportcreate) |
| `0x1068` | [`goal.evaluation.list`](goal.md#goalevaluationlist) |
| `0x1069` | [`presence.rule.test`](presence.md#presenceruletest) |
| `0x10f0` | 画面の[時間のかかる操作](#画面の時間のかかる操作)の終わり |
| `0x1800` 〜 `0x1fff` | RSS、天気、買い物、通信の記録、食事、通知など |
| `0x1800`、`0x1801` | [`rss.feed.create`](rss.md#rssfeedcreate)、[`rss.feed.refresh`](rss.md#rssfeedrefresh) |
| `0x1802`、`0x1807` | [`rss.round.run`](rss.md#rssroundrun)、[`rss.rescore`](rss.md#rssrescore) |
| `0x1803`、`0x1804` | [`rss.article.score`](rss.md#rssarticlescore)、[`rss.article.summarize`](rss.md#rssarticlesummarize) |
| `0x1805`、`0x1806` | [`rss.digest.make`](rss.md#rssdigestmake)、[`rss.discord.post`](rss.md#rssdiscordpost) |
| `0x1810` | [`release.refresh`](release-watch.md#releaserefresh) |
| `0x1818`、`0x1819` | [`shopping.deal.refresh`](shopping.md#shoppingdealrefresh)、[`shopping.search`](shopping.md#shoppingsearch) |
| `0x1820`、`0x1821` | [`repo.create`](repo.md#repocreate)、[`repo.refresh`](repo.md#reporefresh) |
| `0x1822` | [`repo.refresh-all`](repo.md#reporefresh-all) |
| `0x1828` | [`trend.github.read`](misc.md#trendgithubread) |
| `0x1830`、`0x1831` | [`weather.ensemble.make`](weather.md#weatherensemblemake)、[`weather.target.resolve`](weather.md#weathertargetresolve) |
| `0x1832` | [`weather.briefing.make`](weather.md#weatherbriefingmake) |
| `0x1838` | [`packet.summary.read`](packet-monitor.md#packetsummaryread) |
| `0x1839`、`0x183a` | [`packet.endpoint.identify`](packet-monitor.md#packetendpointidentify)、[`packet.process.identify`](packet-monitor.md#packetprocessidentify) |
| `0x183b` | [`packet.capture.inspect`](packet-monitor.md#packetcaptureinspect) |
| `0x1840` | [`config.maps.find`](config.md#configmapsfind) |
| `0x1848`、`0x1849` | [`spending.sync`](spending-log.md#spendingsync)、[`spending.advice.make`](spending-log.md#spendingadvicemake) |
| `0x1850` | [`furusato.suggestion.make`](furusato.md#furusatosuggestionmake) |
| `0x1858` | [`task.agent-run.start`](task.md#taskagent-runstart) |
| `0x1860`、`0x1861` | [`meal.photo.create`](meal.md#mealphotocreate)、[`meal.manual.create`](meal.md#mealmanualcreate) |
| `0x1862`、`0x1863`、`0x1864` | [`meal.edit`](meal.md#mealedit)、[`meal.photo.reanalyze`](meal.md#mealphotoreanalyze)、[`meal.addition.create`](meal.md#mealadditioncreate) |
| `0x1868`、`0x1869` | [`notification.send`](notifications.md#notificationsend)、[`push.test`](push.md#pushtest) |
| `0x1870` | [`recommendation.run`](misc.md#recommendationrun) |

## テスト

| 入力・状況 | 期待結果 |
|---|---|
| すぐ終わる仕事 | 一つの答えに、全部の単位と `data` が入る |
| 長い仕事を、同じ `chain` で送り直す | 途中の姿が返り、仕事は一つのまま |
| 二つの `chain` で同じ対象を頼み、片方を取り消す | 片方は `cancelled`、もう片方は最後まで届く |
| 仕事の途中で再起動し、同じ `chain` を送り直す | `failed` (`interrupted`)。仕事は動かない |
| この端末だけの口で始めた `chain` を、ほかの端末から読む | `404` |
| 10 秒かかる操作のボタンを押す | 1 秒で `202`。待つ間は何も取りに行かず、終わると答えが出る |
| 今の口で始めた要約を待つ画面を開く | `chain.running` の番号が付く。待つ間は取り直さず、終わると 1 秒以内に札が替わる |
