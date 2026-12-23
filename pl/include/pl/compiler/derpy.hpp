#pragma once

#include "pipeline/processing.hpp"

namespace plc {

class PlCompiler {
  plc::Processing &processing;

public:
  PlCompiler(Processing &p) : processing(p) {}
};

} // namespace plc
