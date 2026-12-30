// SPDX-License-Identifier: MIT
#pragma once

#include "ResourcePack.h"
#include <string>

namespace respack {

std::string generateHeader(const ResourcePack& pack);

std::string generateAssembly(const ResourcePack& pack);

std::string generateSource(const ResourcePack& pack);

} // namespace respack
