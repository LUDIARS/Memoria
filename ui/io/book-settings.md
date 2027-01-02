# 本の設定 (`book-settings`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#book-settings`

必須パーツ:

- `book-settings`: いつ新刊を見に行き、どの評価から手がかりにするかを決めます。
- `book-import`: ほかで付けていた記録を、打ち直さずに入れます。

## 読む

### `books.config`

新刊と、薦める本の設定。段は `read`。使うパーツ: `book-settings`、`book-sources`

今の口: `GET /api/books/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `defaultsVersion` | 整数 | 必ず |
| `enabled` | 真偽 | 必ず |
| `maxWatchTargets` | 整数 | 必ず |
| `newReleaseLookaheadDays` | 整数 | 必ず |
| `newReleaseLookbackDays` | 整数 | 必ず |
| `rakutenApplicationId` | 文字 | 必ず |
| `sources` | 組 | 必ず |
| `sources.googleBooks` | 真偽 | 必ず |
| `sources.ndl` | 真偽 | 必ず |
| `sources.openbd` | 真偽 | 必ず |
| `sources.rakuten` | 真偽 | 必ず |
| `suggestionCount` | 整数 | 必ず |
| `watchMinRating` | 整数 | 必ず |
| `weeklyDay` | 整数 | 必ず |
| `weeklyHour` | 整数 | 必ず |

楽天のアプリ ID は、終わりの 4 文字のほかを隠した形で返る。

### `books.import-state`

読んだ本の記録を、前に取り込んだ日。段は `read`。使うパーツ: `book-import`

今の口: `GET /api/books/import/state`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `state.lastImportedCount` | 整数 | 必ず |
| `state.lastImportedOn` | 文字 (空あり) | 無い時がある |

## 行う

### `books.save-config`

新刊と、薦める本の設定を保存する。段は `write`。使うパーツ: `book-settings`、`book-sources`

今の口: `PUT /api/books/config`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `enabled` | 真偽 | 必須 | 入力欄「週に 1 度、新刊を見に行き、薦める本を選び直す」、`{$reads.config.enabled}` |
| `weeklyDay` | 整数 | 必須 | 入力欄「曜日」、`{$reads.config.weeklyDay}` |
| `weeklyHour` | 整数 | 必須 | 入力欄「時刻 (時)」、`{$reads.config.weeklyHour}` |
| `watchMinRating` | 整数 | 必須 | 入力欄「お気に入りとみなす評価」、`{$reads.config.watchMinRating}` |
| `suggestionCount` | 整数 | 必須 | 入力欄「薦める本の数」、`{$reads.config.suggestionCount}` |
| `defaultsVersion` | 整数 | 必須 | `{$reads.config.defaultsVersion}` |
| `maxWatchTargets` | 整数 | 必須 | `{$reads.config.maxWatchTargets}` |
| `newReleaseLookbackDays` | 整数 | 必須 | `{$reads.config.newReleaseLookbackDays}` |
| `newReleaseLookaheadDays` | 整数 | 必須 | `{$reads.config.newReleaseLookaheadDays}` |
| `sources` | 組 | 必須 | `{$reads.config.sources}`、`{"googleBooks":false,"openbd":"{$reads.config.sources.openbd}","ndl":"{$reads.config.sources.ndl}","rakuten":"{$reads.config.sources.rakuten}"}`、`{"googleBooks":true,"openbd":"{$reads.config.sources.openbd}","ndl":"{$reads.config.sources.ndl}","rakuten":"{$reads.config.sources.rakuten}"}`、`{"googleBooks":"{$reads.config.sources.googleBooks}","openbd":false,"ndl":"{$reads.config.sources.ndl}","rakuten":"{$reads.config.sources.rakuten}"}`、`{"googleBooks":"{$reads.config.sources.googleBooks}","openbd":true,"ndl":"{$reads.config.sources.ndl}","rakuten":"{$reads.config.sources.rakuten}"}`、`{"googleBooks":"{$reads.config.sources.googleBooks}","openbd":"{$reads.config.sources.openbd}","ndl":false,"rakuten":"{$reads.config.sources.rakuten}"}`、`{"googleBooks":"{$reads.config.sources.googleBooks}","openbd":"{$reads.config.sources.openbd}","ndl":true,"rakuten":"{$reads.config.sources.rakuten}"}`、`{"googleBooks":"{$reads.config.sources.googleBooks}","openbd":"{$reads.config.sources.openbd}","ndl":"{$reads.config.sources.ndl}","rakuten":false}`、`{"googleBooks":"{$reads.config.sources.googleBooks}","openbd":"{$reads.config.sources.openbd}","ndl":"{$reads.config.sources.ndl}","rakuten":true}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid books config`: 設定に正しくない所があります。曜日は 0 から 6、時刻は 0 から 23、評価は 1 から 5、冊数は 1 から 30 です。

今の口は、設定の全部を置き換える。楽天のアプリ ID を渡さなければ、前の値が残る。

### `books.fill-missing`

出版社や表紙の欠けた本を、まとめて調べて補う。段は `write`。使うパーツ: `book-fill`

今の口: `POST /api/books/enrich-missing`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `result.results[].filled` | 文字の並び | 必ず |
| `result.results[].id` | 整数 | 必ず |
| `result.results[].title` | 文字 | 必ず |
| `result.results[].warning` | 文字 (空あり) | 無い時がある |
| `result.targets` | 整数 | 必ず |

断り:

- `書誌の補完が実行中です`: いま、欠けた情報を補っています。終わるまで待ってください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。

1 度に 20 冊まで。

### `books.import`

読んだ本の記録を取り込む。段は `write`。使うパーツ: `book-import`

今の口: `POST /api/books/import`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `text` | 文字、20971520 文字まで | 必須 | 入力欄「取り込む中身」 |
| `format` | `auto` `csv` `clippings` | 任意 | `auto` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `result.inserted` | 整数 | 必ず |
| `result.parsed` | 整数 | 必ず |
| `result.updated` | 整数 | 必ず |

断り:

- `invalid import payload`: 取り込む中身を読めませんでした。20 MB までの文を貼り付けてください。

## 移る先

`#books`、`/ui/books`
