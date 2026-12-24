// Domain: books
#pragma once
//openBD (鍵は要らない)。和書の表紙と書誌が正確だが、ISBN でしか引けない。ほかの相手が見つけた本を補うのに使う
#include <map>
#include <string>
#include <vector>

#include "books/candidate.hpp"
#include "books/sources/access.hpp"

namespace memoria::server::books {

//ISBN ごとの本。載っていないものは入らない
[[nodiscard]] std::map<std::string, Candidate> look_up_openbd(const Access& access, const std::vector<std::string>& isbns);

//空いている項目を openBD で埋める。表紙だけは、あれば差し替える
[[nodiscard]] std::vector<Candidate> with_openbd(const Access& access, std::vector<Candidate> books);

}
