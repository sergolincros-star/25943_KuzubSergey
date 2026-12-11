/// @file
/// @brief Reading and writing the project data file.

#include "storage.h"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
/// @brief Check for extra data after the last value on the line.
void requireEnd(std::istringstream& row) {
    row >> std::ws;
    if (!row.eof()) {
        throw std::runtime_error("Unexpected data at the end of a line.");
    }
}

/// @brief Read text between double quotes.
std::string readText(std::istringstream& row) {
    row >> std::ws;
    std::string text;
    if (row.peek() != '"' || !(row >> std::quoted(text))) {
        throw std::runtime_error("Expected text in quotes.");
    }
    return text;
}

/// @brief Read one line and handle Windows line endings.
bool readLine(std::istream& input, std::string& line) {
    if (!std::getline(input, line)) {
        return false;
    }
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return true;
}
}

/// @brief Read the projects, members, and tasks from a file.
ProjectList loadProjects(const std::filesystem::path& file) {
    if (!std::filesystem::exists(file)) {
        return {};
    }

    std::ifstream input(file, std::ios::binary);
    std::string line;
    if (!readLine(input, line) || line != "SPMS 1") {
        throw std::runtime_error("Cannot read the project file header.");
    }

    ProjectList projects;
    Project* currentProject = nullptr;
    while (readLine(input, line)) {
        std::istringstream row(line);
        std::string item;
        row >> item;

        if (item == "PROJECT" && currentProject == nullptr) {
            std::string type;
            row >> type;
            const std::string title = readText(row);
            if (type == "individual") {
                projects.push_back(std::make_unique<IndividualProject>(title));
            } else if (type == "team") {
                projects.push_back(std::make_unique<TeamProject>(title));
            } else {
                throw std::runtime_error("Unknown project type.");
            }
            currentProject = projects.back().get();
        } else if (item == "MEMBER" && currentProject != nullptr) {
            currentProject->addMember(readText(row));
        } else if (item == "TASK" && currentProject != nullptr) {
            int status;
            if (!(row >> status) || status < 0 || status > 2) {
                throw std::runtime_error("Unknown task status.");
            }
            const std::string title = readText(row);
            const std::string assignee = readText(row);
            currentProject->addTask({title, assignee, static_cast<TaskStatus>(status)});
        } else if (item == "END" && currentProject != nullptr) {
            currentProject = nullptr;
        } else {
            throw std::runtime_error("Unexpected record in the project file.");
        }
        requireEnd(row);
    }

    if (input.bad() || currentProject != nullptr) {
        throw std::runtime_error("The project file could not be read completely.");
    }
    return projects;
}

/// @brief Write the projects to a temporary file, then replace the old file.
void saveProjects(const std::filesystem::path& file, const ProjectList& projects) {
    auto temporary = file;
    temporary += ".tmp";
    try {
        std::ofstream output(temporary, std::ios::binary);
        output << "SPMS 1\n";
        for (const auto& project : projects) {
            const char* type = project->type() == ProjectType::Individual ? "individual" : "team";
            output << "PROJECT " << type << ' ' << std::quoted(project->title()) << '\n';
            for (const auto& member : project->members()) {
                output << "MEMBER " << std::quoted(member) << '\n';
            }
            for (const Task& task : project->tasks()) {
                output << "TASK " << static_cast<int>(task.status) << ' '
                       << std::quoted(task.title) << ' ' << std::quoted(task.assignee) << '\n';
            }
            output << "END\n";
        }
        output.close();
        if (!output) {
            throw std::runtime_error("Cannot write the project file.");
        }
        // Replace the old file only after the new one is complete.
        std::filesystem::rename(temporary, file);
    } catch (...) {
        std::error_code error;
        std::filesystem::remove(temporary, error);
        throw;
    }
}
