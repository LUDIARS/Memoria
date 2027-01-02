# 手引き (`settings-setup`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#settings-setup`

必須パーツ:

- `setting-doc-list`: 外の道具とのつなぎ方を読みます。

## 読む

### `setting-docs.list`

手引きの一覧。段は `read`。使うパーツ: `setting-doc-list`

今の口: `GET /api/setup-docs`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `docs[].key` | 文字 | 必ず |
| `docs[].title` | 文字 | 必ず |

1 件も無い時: 「手引きはありません。」

## 行う

### `tutorial.restart`

案内をもう一度始める。段は `write`。使うパーツ: `tutorial-restart`

今の口: `POST /api/tutorial/reset`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

見終えた印だけを外す。決めた設定は残る。

## 移る先

`#settings-doc`、`#tutorial`
