#include "FileOrganizer.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

namespace fs = std::filesystem;

int main(int argc, char* argv[]) {
    std::cout << "Parallel File Organizer & Duplicate Detector\n";

    std::string directoryPath;
    size_t threadCount;

    if (argc >= 2) {
        directoryPath = argv[1];
    } else {
        std::cout << "Enter directory path: ";
        std::getline(std::cin, directoryPath);
    }

    if (argc >= 3) {
        threadCount = static_cast<size_t>(std::stoul(argv[2]));
    } else {
        unsigned int hardwareThreads = std::thread::hardware_concurrency();
        threadCount = hardwareThreads == 0 ? 4 : hardwareThreads;

        std::cout << "Enter worker thread count or press Enter for default (" 
                  << threadCount << "): ";

        std::string input;
        std::getline(std::cin, input);

        if (!input.empty()) {
            threadCount = static_cast<size_t>(std::stoul(input));
        }
    }

    if (threadCount == 0) {
        threadCount = 1;
    }

    fs::path targetDirectory(directoryPath);

    if (!fs::exists(targetDirectory) || !fs::is_directory(targetDirectory)) {
        std::cerr << "Error: directory does not exist.\n";
        return 1;
    }

    std::cout << "Target directory: " << targetDirectory.string() << "\n";
    std::cout << "Worker threads: " << threadCount << "\n";

    FileOrganizer organizer(targetDirectory);

    std::vector<fs::path> files = organizer.collectFiles();

    if (files.empty()) {
        std::cout << "No files found.\n";
        return 0;
    }

    std::cout << "\nFiles found: " << files.size() << "\n";

    auto startSingle = std::chrono::high_resolution_clock::now();
    AnalysisResult singleResult = organizer.analyzeSingleThread(files);
    auto endSingle = std::chrono::high_resolution_clock::now();

    std::chrono::duration<double> singleTime = endSingle - startSingle;

    auto startMulti = std::chrono::high_resolution_clock::now();
    AnalysisResult multiResult = organizer.analyzeMultiThread(files, threadCount);
    auto endMulti = std::chrono::high_resolution_clock::now();

    std::chrono::duration<double> multiTime = endMulti - startMulti;

    std::cout << "\nSingle-thread analysis time: " << singleTime.count() << " s\n";
    std::cout << "Thread pool analysis time: " << multiTime.count() << " s\n";

    if (multiTime.count() > 0) {
        std::cout << "Speedup: " << singleTime.count() / multiTime.count() << "x\n";
    }

    organizer.printStatistics(multiResult);

    std::cout << "\nDo you want to organize/move files into category folders? (yes/no): ";

    std::string choice;
    std::cin >> choice;

    if (choice == "yes" || choice == "YES" || choice == "Yes") {
        organizer.organizeFiles(multiResult);
        std::cout << "Files organized successfully.\n";
    } else {
        std::cout << "Files were not moved. Analysis only mode completed.\n";
    }

    return 0;
}