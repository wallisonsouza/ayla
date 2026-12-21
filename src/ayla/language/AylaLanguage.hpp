#pragma once

#include "celestia/frontend/language/LanguageDefinition.hpp"

namespace ayla::language {

celestia::LanguageDefinition create_definition();

void register_operators(celestia::LanguageDefinition &definition);
void register_tokens(celestia::LanguageDefinition &definition);

}