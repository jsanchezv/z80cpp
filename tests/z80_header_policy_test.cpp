// Prueba de regresión de política de las cabeceras públicas (README: "Usage /
// Integration -> Portability"). Escanea el código fuente de include/*.h tras
// eliminar comentarios y literales, y falla si se reintroduce alguno de los
// patrones que rompían a los consumidores:
//
//   * always_inline / __forceinline: el inline forzado de las llamadas del
//     bus era frágil a través de límites de unidad de traducción. La política
//     actual es inline normal por defecto, con opt-in vía Z80_FORCE_INLINE
//     definido por el consumidor.
//   * [[nodiscard]] sin envolver: es un atributo de C++17 y las cabeceras
//     deben seguir siendo válidas en C++11/14. La única ocurrencia permitida
//     es la definición de la macro de compatibilidad Z80_NODISCARD en
//     z80_types.h.
//   * __builtin_expect sin envolver: debe usarse siempre a través de
//     Z80_LIKELY / Z80_UNLIKELY, que ya incluyen la salvaguarda para
//     compiladores sin esa intrínseca. Solo se permiten las definiciones de
//     esas macros en z80_types.h.
//
// Los comentarios del propio código mencionan estos nombres a propósito
// (documentan la política), por eso el escaneo elimina primero comentarios y
// literales: solo se analiza código real.

#include "z80_test_support.h"

#include <array>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>

namespace {

using z80_test_support::TestResults;

enum class ScanState : uint8_t {
    Code,
    LineComment,
    BlockComment,
    InString,
    InChar,
};

// Elimina comentarios C/C++ y literales de cadena/carácter, conservando los
// saltos de línea para que los números de línea sigan siendo válidos. Los
// nombres que queden en comentarios (la política los documenta) así no se
// confunden con código.
std::string stripCommentsAndLiterals(const std::string& source) {
    std::string code;
    code.reserve(source.size());
    ScanState state = ScanState::Code;

    for (size_t i = 0; i < source.size(); ++i) {
        const char current = source[i];
        const char next = (i + 1 < source.size()) ? source[i + 1] : '\0';

        switch (state) {
            case ScanState::Code:
                if (current == '/' && next == '/') {
                    state = ScanState::LineComment;
                    ++i;
                } else if (current == '/' && next == '*') {
                    state = ScanState::BlockComment;
                    ++i;
                } else if (current == '"') {
                    state = ScanState::InString;
                } else if (current == '\'') {
                    state = ScanState::InChar;
                } else {
                    code += current;
                }
                break;
            case ScanState::LineComment:
                if (current == '\n') {
                    state = ScanState::Code;
                    code += current;
                }
                break;
            case ScanState::BlockComment:
                if (current == '*' && next == '/') {
                    state = ScanState::Code;
                    ++i;
                } else if (current == '\n') {
                    code += current;
                }
                break;
            case ScanState::InString:
                if (current == '\\') {
                    ++i;
                } else if (current == '"') {
                    state = ScanState::Code;
                } else if (current == '\n') {
                    // Literal sin cerrar: se ignora el resto de la línea para no
                    // arrastrar código falso al escaneo.
                    state = ScanState::Code;
                    code += current;
                }
                break;
            case ScanState::InChar:
                if (current == '\\') {
                    ++i;
                } else if (current == '\'') {
                    state = ScanState::Code;
                }
                break;
        }
    }

    return code;
}

bool isIdentifierCharacter(char character) {
    return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '_';
}

// Busca token como palabra completa: no coincide con subcadenas dentro de
// identificadores más largos.
bool containsWord(const std::string& text, const std::string& token) {
    size_t position = 0;
    while ((position = text.find(token, position)) != std::string::npos) {
        const bool leftBoundary = position == 0 || !isIdentifierCharacter(text[position - 1]);
        const size_t tokenEnd = position + token.size();
        const bool rightBoundary = tokenEnd == text.size() || !isIdentifierCharacter(text[tokenEnd]);
        if (leftBoundary && rightBoundary) {
            return true;
        }
        position += 1;
    }
    return false;
}

std::string trim(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t");
    if (first == std::string::npos) {
        return "";
    }
    const size_t last = text.find_last_not_of(" \t");
    return text.substr(first, last - first + 1);
}

// Únicas ocurrencias toleradas: las definiciones de las macros de
// compatibilidad en z80_types.h, que mapean los nombres portables a la
// escritura específica del compilador bajo salvaguardas de preprocesador.
// La comprobación de "estar en z80_types.h" la hace el llamador para no
// tener tres parámetros de tipo similar adyacentes.
bool isToleratedMacroDefinition(const std::string& token, const std::string& trimmedLine) {
    if (trimmedLine.empty() || trimmedLine[0] != '#') {
        return false;
    }
    if (token == "[[nodiscard") {
        return trimmedLine.find("define Z80_NODISCARD") != std::string::npos;
    }
    if (token == "__builtin_expect") {
        return trimmedLine.find("define Z80_LIKELY") != std::string::npos
               || trimmedLine.find("define Z80_UNLIKELY") != std::string::npos;
    }
    // always_inline / __forceinline nunca se toleran: la política de inline
    // vive en la macro Z80_FORCE_INLINE, que el consumidor redefine.
    return false;
}

// Tokens prohibidos por línea de código. Los que empiezan por "[[" se buscan
// como prefijo para atrapar también [[nodiscard("motivo")]].
const std::array<const char*, 6> kForbiddenTokens = {
    "always_inline", "__always_inline__", "__forceinline", "[[nodiscard", "[[maybe_unused", "__builtin_expect",
};

// Devuelve el número de violaciones encontradas en una cabecera ya limpia.
int findViolations(const std::string& fileName, const std::string& code, TestResults& results) {
    std::istringstream stream(code);
    std::string line;
    size_t lineNumber = 0;
    int violations = 0;

    const bool inCompatHeader = (fileName == "z80_types.h");

    while (std::getline(stream, line)) {
        ++lineNumber;
        const std::string trimmedLine = trim(line);

        for (const char* token : kForbiddenTokens) {
            if (!containsWord(line, token) && line.find(token) == std::string::npos) {
                continue;
            }
            if (inCompatHeader && isToleratedMacroDefinition(token, trimmedLine)) {
                continue;
            }
            ++violations;
            results.checks += 1;
            results.failures += 1;
            std::cout << "  FAIL: " << fileName << ":" << lineNumber << " uses forbidden token '" << token
                      << "': " << trimmedLine << std::endl;
        }
    }

    if (violations == 0) {
        results.checks += 1;
        std::cout << "  PASS: " << fileName
                  << " keeps the portability policy (no forced inlining, no bare C++17 "
                     "attributes)"
                  << std::endl;
    }
    return violations;
}

// Lee una cabecera pública y la escanea. Falla de forma explícita si no
// puede abrirse, para no confundir "no encontrado" con "limpio".
int scanPublicHeader(const std::string& includeDirectory, const std::string& fileName, TestResults& results) {
    const std::string path = includeDirectory + "/" + fileName;
    std::ifstream file(path);
    if (!file) {
        results.checks += 1;
        results.failures += 1;
        std::cout << "  FAIL: cannot open public header " << path << std::endl;
        return 1;
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();
    const std::string code = stripCommentsAndLiterals(buffer.str());
    std::cout << "Scanning " << fileName << " for the header portability policy..." << std::endl;
    return findViolations(fileName, code, results);
}

} // namespace

int main() {
    try {
        const std::string includeDirectory = Z80CPP_INCLUDE_DIR;
        std::cout << "Header policy test: scanning " << includeDirectory << std::endl;

        TestResults results;
        int violations = 0;
        violations += scanPublicHeader(includeDirectory, "z80.h", results);
        violations += scanPublicHeader(includeDirectory, "z80_bus_interface.h", results);
        violations += scanPublicHeader(includeDirectory, "z80_types.h", results);

        std::cout << "Header policy test: " << results.checks - results.failures << "/" << results.checks
                  << " checks passed" << std::endl;
        return violations == 0 && results.failures == 0 ? 0 : 1;
    } catch (const std::exception& exception) {
        std::cout << "FAIL: Unexpected exception: " << exception.what() << std::endl;
        return 1;
    }
}