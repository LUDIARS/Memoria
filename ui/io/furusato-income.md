# 年収と控除 (`furusato-income`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#furusato-income`

必須パーツ:

- `furusato-income`: 自分の上限の目安を出します。

## 読む

### `furusato-income.get`

年収と家族、控除の上限の目安。段は `read`。使うパーツ: `furusato-income`

今の口: `GET /plugins/furusato-nozei/api/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `limit.limitYen` | 整数 | 必ず |
| `limit.note` | 文字 | 必ず |
| `settings.annual_income_yen` | 整数 | 必ず |
| `settings.dependents_general` | 整数 | 必ず |
| `settings.dependents_specific` | 整数 | 必ず |
| `settings.marital_status` | `single` `spouse_deduction` | 必ず |
| `settings.other_deductions_yen` | 整数 | 必ず |
| `settings.social_insurance_rate` | 数 | 必ず |

## 行う

### `furusato-income.save`

年収と家族を保存して、上限を計算し直す。段は `write`。使うパーツ: `furusato-income`

今の口: `POST /plugins/furusato-nozei/api/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `annual_income_yen` | 整数 | 任意 | 入力欄「年収 (円)」 |
| `marital_status` | `single` `spouse_deduction` | 任意 | 入力欄「配偶者控除」 |
| `dependents_general` | 整数 | 任意 | 入力欄「扶養している家族 (人)」 |
| `dependents_specific` | 整数 | 任意 | 入力欄「扶養している 19 歳から 22 歳の家族 (人)」 |
| `social_insurance_rate` | 数 | 任意 | 入力欄「社会保険料の割合」 |
| `other_deductions_yen` | 整数 | 任意 | 入力欄「そのほかの控除 (円)」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `limit.limitYen` | 整数 | 必ず |

断り:

- `本文は JSON のオブジェクトで送ってください`: 送った中身を読めませんでした。画面を開き直してください。

社会保険料の割合は 0 から 0.3 に収める。

## 移る先

`#furusato`
