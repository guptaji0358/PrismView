#pragma once

#include "MeshConverter.h"

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace pv {

// Done steps out of outputs.size() * MeshConverter::kProgressSteps, and what is happening.
// May be called from several threads at once.
using BatchProgressFn = std::function<void(int done, const std::string& label)>;

// Converts one input to every output path, several at a time. Results are in the order of `outputs`.
// Outputs not started when `cancel` becomes true are left unwritten.
std::vector<ConvertResult> convertBatch(const std::string& input, const std::vector<std::string>& outputs,
                                        const std::atomic<bool>& cancel, const BatchProgressFn& progress);

} // namespace pv
