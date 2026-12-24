// Domain: spending-log
#pragma once
//支出の記録の形 (server/spending-log/contract.ts)。金額・場所・品名を含むので、この領域の外とログへは出さない
#include <portus/json.hpp>

namespace memoria::server::spending_log {

inline constexpr const char* kPrivacyClass = "sensitive.financial_location";
inline constexpr const char* kRetentionScope = "local_only";

//LLM へ渡してよい範囲。広いほうは、本人が Memoria で同意したときだけ付く (Quaestor からは付けられない)
inline constexpr const char* kDiaryOnly = "diary_only";
inline constexpr const char* kDiaryAndAdvice = "diary_and_spending_advice";

//どちらも、知らない項目を落とし、項目を決まった順に並べて返す。形が違えば std::runtime_error (文は ZodError と同じ)
[[nodiscard]] portus::Json check_export(const portus::Json& written);		//Quaestor が返した全体
[[nodiscard]] portus::Json check_stored_record(const portus::Json& stored);		//DB の行から組み立てた 1 件

}
