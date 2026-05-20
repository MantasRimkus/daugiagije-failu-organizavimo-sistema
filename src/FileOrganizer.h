#ifndef FILE_ORGANIZER_H
#define FILE_ORGANIZER_H

#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

enum class FileCategory {
    Images,
    Documents,
    Videos,
    Music,
    Archives,
    Code,
    Other
};

struct FileInfo {
    fs::path path;
    FileCategory category;
    std::uint64_t hash;
    std::uintmax_t size;
};

struct AnalysisResult {
    std::vector<FileInfo> files;
    std::unordered_map<std::string, int> categoryCounts;
    std::unordered_map<std::uint64_t, std::vector<fs::path>> duplicates;
};

class FileOrganizer {
public:
    explicit FileOrganizer(fs::path targetDirectory);

    std::vector<fs::path> collectFiles() const;

    AnalysisResult analyzeSingleThread(const std::vector<fs::path>& files);
    AnalysisResult analyzeMultiThread(const std::vector<fs::path>& files, size_t threadCount);

    void printStatistics(const AnalysisResult& result) const;
    void organizeFiles(const AnalysisResult& result);

private:
    fs::path targetDirectory;

    FileInfo analyzeFile(const fs::path& filePath) const;

    FileCategory categorizeFile(const fs::path& filePath) const;
    std::string categoryToString(FileCategory category) const;
    fs::path categoryFolder(FileCategory category) const;

    std::uint64_t calculateFileHash(const fs::path& filePath) const;
};

#endif