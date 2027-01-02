#include "ConvertBatch.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace pv {
namespace {

std::string lowerExtension(const std::string& path) {
    std::string ext = fs::u8path(path).extension().u8string();
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

// Every job loads the whole model, so free memory limits how many can run together.
size_t workerCount(const std::string& input, size_t jobs) {
    size_t workers = std::max(1u, std::thread::hardware_concurrency());
#ifdef _WIN32
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    std::error_code ec;
    const uintmax_t size = fs::file_size(fs::u8path(input), ec);
    if (!ec && GlobalMemoryStatusEx(&memory)) {
        // Rough peak of one job: a fixed base plus many times the file size.
        const unsigned long long perJob = 200ULL * 1024 * 1024 + 6ULL * size;
        workers = std::min<size_t>(workers, static_cast<size_t>(std::max(1ULL, memory.ullAvailPhys / perJob)));
    }
#endif
    return std::min(workers, std::max<size_t>(1, jobs));
}

// LWS also writes the .lwo beside it, and IRR the .irrmesh: such pairs must not run together.
std::string sharedFileKey(const std::string& output) {
    const std::string ext = lowerExtension(output);
    std::string base = fs::u8path(output).replace_extension().u8string();
    if (ext == ".lwo" || ext == ".lws") return base + ".lwo";
    if (ext == ".irr" || ext == ".irrmesh") return base + ".irrmesh";
    return output;
}

} // namespace

std::vector<ConvertResult> convertBatch(const std::string& input, const std::vector<std::string>& outputs,
                                        const std::atomic<bool>& cancel, const BatchProgressFn& progress) {
    std::vector<ConvertResult> results(outputs.size());

    std::atomic<int> done{0};
    const auto report = [&](int total, const std::string& label) {
        if (progress) progress(total, label);
    };

    // Blender formats share one Blender run, which starts Blender and loads the model only once.
    std::vector<size_t> blenderJobs;
    if (MeshConverter::isReadableExtension(input) && !MeshConverter::findBlender().empty()) {
        for (size_t i = 0; i < outputs.size(); ++i) {
            if (MeshConverter::writesWithBlender(input, outputs[i])) blenderJobs.push_back(i);
        }
    }
    if (blenderJobs.size() < 2) blenderJobs.clear();
    const auto runBlender = [&] {
        if (blenderJobs.empty() || cancel.load()) return;
        report(done.load(), "Writing " + std::to_string(blenderJobs.size()) + " formats with Blender");
        std::vector<std::string> files;
        for (const size_t i : blenderJobs) files.push_back(outputs[i]);
        std::vector<ConvertResult> written = MeshConverter::convertTogetherWithBlender(input, files);
        for (size_t k = 0; k < blenderJobs.size(); ++k) results[blenderJobs[k]] = std::move(written[k]);
        report(done += static_cast<int>(blenderJobs.size()) * MeshConverter::kProgressSteps, "Blender formats done");
    };

    // Only Blender opens .blend, USD and Alembic. Run it first and read its GLB for the other
    // formats, so that Blender is not started again for each of them.
    std::string source = input;
    const bool blenderInput = MeshConverter::isBlendExtension(input);
    if (blenderInput) {
        runBlender();
        for (const size_t i : blenderJobs) {
            if (results[i].ok && lowerExtension(outputs[i]) == ".glb") source = outputs[i];
        }
    }

    // A group runs on one thread, in the order the outputs were given.
    std::vector<std::string> keys;
    std::vector<std::vector<size_t>> groups;
    for (size_t i = 0; i < outputs.size(); ++i) {
        if (std::find(blenderJobs.begin(), blenderJobs.end(), i) != blenderJobs.end()) continue;
        const std::string key = sharedFileKey(outputs[i]);
        const size_t at = static_cast<size_t>(std::find(keys.begin(), keys.end(), key) - keys.begin());
        if (at == keys.size()) {
            keys.push_back(key);
            groups.emplace_back();
        }
        groups[at].push_back(i);
    }

    std::atomic<size_t> nextGroup{0};
    const auto work = [&] {
        for (size_t g = nextGroup++; g < groups.size(); g = nextGroup++) {
            for (const size_t i : groups[g]) {
                if (cancel.load()) continue;
                const std::string name = fs::u8path(outputs[i]).filename().u8string();
                int reported = 0;
                results[i] = MeshConverter::convert(source, outputs[i], [&](int step, int, const std::string& label) {
                    const int total = done += step - reported;
                    reported = step;
                    report(total, outputs.size() > 1 ? name + ": " + label : label);
                });
                done += MeshConverter::kProgressSteps - reported;
            }
        }
    };

    std::vector<std::thread> helpers;
    for (size_t i = 1; i < workerCount(source, groups.size()); ++i) helpers.emplace_back(work);
    // For other inputs Blender runs beside the converters, as one more job.
    if (!blenderInput) runBlender();
    work();
    for (std::thread& helper : helpers) helper.join();
    for (ConvertResult& r : results) {
        if (!r.ok && r.error.empty() && cancel.load()) r.error = "Conversion cancelled.";
    }
    return results;
}

} // namespace pv
