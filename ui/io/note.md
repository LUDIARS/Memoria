# 記事 (`note`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

記事 1 つを読みます。

開く所: `#note`

受け取る値 (`#note?名前=値`): `id`

必須パーツ:

- `note-body`: 記事の本文を読むためです。

## 読む

### `notes.show`

記事 1 つの本文。段は `read`。使うパーツ: `note-body`

今の口: `GET /api/tabula/pages/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字、100 文字まで | 必須 | `{$props.id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `document.html` | 文字 | 必ず |

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `local_tabula_only`: Memoria を動かしている PC から開いた時だけ使えます。
- `Invalid URL`: Tabula の番地が正しくありません。Memoria を動かしている PC の設定を見てください。
- `Invalid Tabula endpoint`: Tabula の番地が正しくありません。Memoria を動かしている PC の設定を見てください。
- `Invalid MEMORIA_TABULA_MODE`: Tabula を手元と共有のどちらで使うかの設定が、正しくありません。Memoria を動かしている PC の設定を見てください。
- `MEMORIA_TABULA_URL is required from the service catalog`: 手元の Tabula の番地が設定されていません。Memoria を動かしている PC の設定を見てください。
- `TABULA_URL is required`: 共有の Tabula の番地が設定されていません。Memoria を動かしている PC の設定を見てください。
- `Tabula read token is required`: Tabula を読む鍵が設定されていません。Memoria を動かしている PC の設定を見てください。

本文は、ほかの人が書いた HTML。Tabula が断った時の語は「Tabula の取得に失敗しました (番号)」で、番号が入るので言い換え表に書けない。

### `notes.place`

ノートの置き場所 (Tabula) と、手元か共有か。段は `read`。使うパーツ: `note-body`

今の口: `GET /api/tabula`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `mode` | `local` `shared` | 必ず |
| `url` | 文字 | 必ず |

断り:

- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `local_tabula_only`: Memoria を動かしている PC から開いた時だけ使えます。
- `Invalid URL`: Tabula の番地が正しくありません。Memoria を動かしている PC の設定を見てください。
- `Invalid Tabula endpoint`: Tabula の番地が正しくありません。Memoria を動かしている PC の設定を見てください。
- `Invalid MEMORIA_TABULA_MODE`: Tabula を手元と共有のどちらで使うかの設定が、正しくありません。Memoria を動かしている PC の設定を見てください。
- `MEMORIA_TABULA_URL is required from the service catalog`: 手元の Tabula の番地が設定されていません。Memoria を動かしている PC の設定を見てください。
- `TABULA_URL is required`: 共有の Tabula の番地が設定されていません。Memoria を動かしている PC の設定を見てください。

mode が local の時、url は /tabula/ から始まる道。

## 移る先

`#notes`
