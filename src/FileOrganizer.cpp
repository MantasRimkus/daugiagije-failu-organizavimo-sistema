#include "FileOrganizer.h"
#include "ThreadPool.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <set>

FileOrganizer::FileOrganizer(fs::path targetDirectory)
    : targetDirectory(std::move(targetDirectory)) {}

std::vector<fs::path> FileOrganizer::collectFiles() const {
    std::vector<fs::path> files;

    if (!fs::exists(targetDirectory) || !fs::is_directory(targetDirectory)) {
        return files;
    }

    for (const auto& entry : fs::recursive_directory_iterator(targetDirectory)) {
        if (entry.is_regular_file()) {
            files.push_back(entry.path());
        }
    }

    return files;
}

AnalysisResult FileOrganizer::analyzeSingleThread(const std::vector<fs::path>& files) {
    AnalysisResult result;

    for (const auto& file : files) {
        FileInfo info = analyzeFile(file);
        result.files.push_back(info);
        result.categoryCounts[categoryToString(info.category)]++;
        result.duplicates[info.hash].push_back(info.path);
    }

    return result;
}

AnalysisResult FileOrganizer::analyzeMultiThread(const std::vector<fs::path>& files, size_t threadCount) {
    AnalysisResult result;
    ThreadPool pool(threadCount);

    std::vector<std::future<FileInfo>> futures;

    for (const auto& file : files) {
        futures.push_back(pool.enqueue([this, file]() {
            return analyzeFile(file);
        }));
    }

    std::mutex resultMutex;

    for (auto& future : futures) {
        FileInfo info = future.get();

        std::lock_guard<std::mutex> lock(resultMutex);
        result.files.push_back(info);
        result.categoryCounts[categoryToString(info.category)]++;
        result.duplicates[info.hash].push_back(info.path);
    }

    return result;
}

FileInfo FileOrganizer::analyzeFile(const fs::path& filePath) const {
    FileInfo info;
    info.path = filePath;
    info.category = categorizeFile(filePath);
    info.hash = calculateFileHash(filePath);

    try {
        info.size = fs::file_size(filePath);
    } catch (...) {
        info.size = 0;
    }

    return info;
}

FileCategory FileOrganizer::categorizeFile(const fs::path& filePath) const {
    std::string ext = filePath.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    static const std::set<std::string> images = {
        ".jpg", ".jpeg", ".png", ".gif", ".bmp", ".webp"
    };

    static const std::set<std::string> documents = {
        ".pdf", ".doc", ".docx", ".txt", ".rtf", ".odt"
    };

    static const std::set<std::string> videos = {
        ".mp4", ".avi", ".mkv", ".mov", ".wmv"
    };

    static const std::set<std::string> music = {
        ".mp3", ".wav", ".flac", ".aac"
    };

    static const std::set<std::string> archives = {
        ".zip", ".rar", ".7z", ".tar", ".gz"
    };

    static const std::set<std::string> code = {
        ".cpp", ".h", ".hpp", ".py", ".java", ".js", ".html", ".css"
    };

    if (images.count(ext)) return FileCategory::Images;
    if (documents.count(ext)) return FileCategory::Documents;
    if (videos.count(ext)) return FileCategory::Videos;
    if (music.count(ext)) return FileCategory::Music;
    if (archives.count(ext)) return FileCategory::Archives;
    if (code.count(ext)) return FileCategory::Code;

    return FileCategory::Other;
}

std::string FileOrganizer::categoryToString(FileCategory category) const {
    switch (category) {
        case FileCategory::Images: return "Images";
        case FileCategory::Documents: return "Documents";
        case FileCategory::Videos: return "Videos";
        case FileCategory::Music: return "Music";
        case FileCategory::Archives: return "Archives";
        case FileCategory::Code: return "Code";
        default: return "Other";
    }
}

fs::path FileOrganizer::categoryFolder(FileCategory category) const {
    return targetDirectory / categoryToString(category);
}

std::uint64_t FileOrganizer::calculateFileHash(const fs::path& filePath) const {
    std::ifstream file(filePath, std::ios::binary);

    if (!file) {
        return 0;
    }

    // FNV-1a 64-bit hash. Paprastas ir tinkamas dublikatų aptikimo demonstracijai.
    const std::uint64_t fnvOffset = 14695981039346656037ull;
    const std::uint64_t fnvPrime = 1099511628211ull;

    std::uint64_t hash = fnvOffset;
    char byte;

    while (file.get(byte)) {
        hash ^= static_cast<unsigned char>(byte);
        hash *= fnvPrime;
    }

    return hash;
}

void FileOrganizer::printStatistics(const AnalysisResult& result) const {
    std::cout << "\nStatistics:\n";

    const std::vector<std::string> categories = {
        "Images", "Documents", "Videos", "Music", "Archives", "Code", "Other"
    };

    for (const auto& category : categories) {
        auto it = result.categoryCounts.find(category);
        int count = (it == result.categoryCounts.end()) ? 0 : it->second;
        std::cout << category << ": " << count << "\n";
    }

    int duplicateGroups = 0;

    for (const auto& pair : result.duplicates) {
        if (pair.second.size() > 1) {
            duplicateGroups++;
        }
    }

    std::cout << "\nDuplicate groups found: " << duplicateGroups << "\n";

    int groupNumber = 1;
    for (const auto& pair : result.duplicates) {
        if (pair.second.size() > 1) {
            std::cout << "Duplicate group #" << groupNumber++ << ":\n";
            for (const auto& path : pair.second) {
                std::cout << "  " << path.string() << "\n";
            }
        }
    }
}

void FileOrganizer::organizeFiles(const AnalysisResult& result) {
    for (const auto& info : result.files) {
        fs::path destinationFolder = categoryFolder(info.category);

        try {
            fs::create_directories(destinationFolder);

            fs::path destination = destinationFolder / info.path.filename();

            if (info.path == destination) {
                continue;
            }

            int counter = 1;
            while (fs::exists(destination)) {
                destination = destinationFolder /
                    (info.path.stem().string() + "_" + std::to_string(counter) + info.path.extension().string());
                counter++;
            }

            fs::rename(info.path, destination);
        } catch (const std::exception& e) {
            std::cerr << "Could not move file " << info.path << ": " << e.what() << "\n";
        }
    }
}