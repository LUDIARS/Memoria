# ふるさと納税の AI の提案 (`furusato-advice`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#furusato-advice`

受け取る値 (`#furusato-advice?名前=値`): `year`

必須パーツ:

- `furusato-advice`: 残りの枠で何を選ぶかを、AI に聞きます。

## 読む

### `furusato-advice.latest`

いちばん新しい、AI の提案。段は `read`。使うパーツ: `furusato-advice`

今の口: `GET /plugins/furusato-nozei/api/suggestions/latest`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `year` | 整数 | 任意 | `{$props.year\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `suggestion` | 組 (空あり) | 必ず |
| `suggestion.body_md` | 文字 | 無い時がある |
| `suggestion.created_at` | ISO 8601 の時刻 | 無い時がある |

まだ無ければ null。中身は Markdown。

## 行う

### `furusato-advice.ask`

記録と残りの枠をもとに、AI に提案を書かせる。段は `write`。使うパーツ: `furusato-advice`

今の口: `POST /plugins/furusato-nozei/api/suggest`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `year` | 整数 | 任意 | `{$props.year\|num}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `本文は JSON のオブジェクトで送ってください`: 送った中身を読めませんでした。画面を開き直してください。

AI が失敗した時は 502 で、AI の側の文をそのまま返す。空の返事の時は「(提案の生成に失敗しました)」を提案として残す。

## 移る先

`#furusato`
