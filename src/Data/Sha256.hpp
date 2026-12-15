#pragma once

#include <string>
#include <string_view>

namespace e33
{
// SHA-256 em hex minúsculo. Existe para conferir o que veio da API: uma
// tabela truncada ou adulterada no caminho não pode virar "dados do jogo".
[[nodiscard]] std::string sha256_hex(std::string_view data);
} // namespace e33
