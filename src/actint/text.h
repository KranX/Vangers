#ifndef VANGERS_ACTINT_TEXT_H
#define VANGERS_ACTINT_TEXT_H

#include "../settings/text_encoding.h"

#include <string>
#include <string_view>

namespace vangers::actint {

char *copy_text(std::string_view text);
std::string raster_text(std::string_view text, std::size_t glyph_count);

} // namespace vangers::actint

#endif
