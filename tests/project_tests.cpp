#include "project.h"
#include "storage.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
// Fail the test if the check is false.
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

// Check that the action throws the expected exception.
template <typename Exception, typename Action>
void expectError(Action action) {
    try {
        action();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error("Expected an exception.");
}

class TestFolder {
public:
    // Make a separate folder for a test.
    TestFolder() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        folder = std::filesystem::temp_directory_path() / ("student-project-test-" + std::to_string(stamp));
        check(std::filesystem::create_directory(folder), "Could not make a test folder.");
    }

    // Remove the test folder and its files.
    ~TestFolder() {
        std::error_code error;
        std::filesystem::remove_all(folder, error);
    }

    std::filesystem::path folder;
};

// Test project names and renaming.
void projectNames() {
    IndividualProject project("Coursework");
    check(project.title() == "Coursework", "Wrong project title.");
    project.rename("Library");
    check(project.title() == "Library", "Rename failed.");
    expectError<std::invalid_argument>([] { TeamProject project(" \t"); });
    expectError<std::invalid_argument>([&] { project.rename("Two\nlines"); });
    check(project.title() == "Library", "An invalid rename changed the title.");
}

// Check that an individual project can have only one member.
void individualMemberLimit() {
    IndividualProject individual("Research");
    Project& project = individual;
    check(project.type() == ProjectType::Individual, "Wrong project type.");
    project.addMember("Anna");
    expectError<std::invalid_argument>([&] { project.addMember("Ivan"); });
    check(project.members().size() == 1, "An individual project got two members.");
    project.removeMember(0);
    project.addMember("Ivan");
    check(project.members().front() == "Ivan", "The new member was not added.");
    expectError<std::out_of_range>([&] { project.removeMember(1); });
}

// Check that a team accepts different members and rejects duplicates.
void teamMembers() {
    TeamProject team("Robot");
    Project& project = team;
    check(project.type() == ProjectType::Team, "Wrong project type.");
    project.addMember("Anna");
    project.addMember("Ivan");
    expectError<std::invalid_argument>([&] { project.addMember("Anna"); });
    expectError<std::invalid_argument>([&] { project.addMember(""); });
    check(project.members().size() == 2, "The member list changed after invalid input.");
}

// Check how the task count changes when a task is done or removed.
void taskProgress() {
    TeamProject project("Robot");
    project.addMember("Anna");
    project.addTask({"Draw CAD model", "Anna"});
    project.addTask({"Buy motors", ""});
    check(project.completedTasks() == 0, "New tasks should be open.");

    project.updateTask(0, {"Draw CAD model", "Anna", TaskStatus::InProgress});
    check(project.completedTasks() == 0, "In-progress work was counted as complete.");
    project.updateTask(0, {"Finish CAD model", "Anna", TaskStatus::Done});
    check(project.tasks().front().title == "Finish CAD model", "Task title was not updated.");
    check(project.completedTasks() == 1, "Completed task was not counted.");
    project.removeTask(0);
    check(project.tasks().size() == 1 && project.completedTasks() == 0, "Task removal failed.");
}

// Check that bad task data and invalid positions are rejected.
void invalidTaskChanges() {
    TeamProject project("Robot");
    project.addTask({"Buy motors", ""});
    expectError<std::invalid_argument>([&] { project.addTask({"", ""}); });
    expectError<std::invalid_argument>([&] { project.updateTask(0, {"Buy motors", "Unknown"}); });
    expectError<std::invalid_argument>([&] {
        project.addTask({"Test", "", static_cast<TaskStatus>(9)});
    });
    expectError<std::out_of_range>([&] { project.updateTask(1, {"Missing task", ""}); });
    expectError<std::out_of_range>([&] { project.removeTask(1); });
    check(project.tasks().size() == 1 && project.tasks().front().assignee.empty(),
          "An invalid operation changed the tasks.");
}

// Check that removing a member clears only their assignments.
void removedMemberAssignments() {
    TeamProject project("Robot");
    project.addMember("Anna");
    project.addMember("Ivan");
    project.addTask({"CAD", "Anna", TaskStatus::Done});
    project.addTask({"Motors", "Ivan", TaskStatus::InProgress});
    project.removeMember(0);
    check(project.tasks()[0].assignee.empty(), "Old assignment was not cleared.");
    check(project.tasks()[1].assignee == "Ivan", "Another member lost a task.");
    check(project.completedTasks() == 1, "Removing a member changed task status.");
}

// Check that saving and loading keeps project and task data.
void saveAndLoad() {
    TestFolder temp;
    const auto file = temp.folder / "projects.txt";
    check(loadProjects(file).empty(), "Missing file should give an empty list.");

    const std::string title = u8"Project \"A\" \\ \u0422\u0435\u0441\u0442";
    ProjectList projects;
    projects.push_back(std::make_unique<IndividualProject>(title));
    projects.push_back(std::make_unique<TeamProject>("Robot"));
    projects[0]->addMember("Anna");
    projects[0]->addTask({"Report", "Anna", TaskStatus::Done});
    projects[1]->addTask({"Plan", "", TaskStatus::InProgress});
    saveProjects(file, projects);

    ProjectList loaded = loadProjects(file);
    check(loaded.size() == 2, "Some projects were lost.");
    check(loaded[0]->title() == title, "Quoted or UTF-8 text was not restored.");
    check(loaded[0]->type() == ProjectType::Individual, "Individual project type was lost.");
    check(loaded[1]->type() == ProjectType::Team, "Team project type was lost.");
    expectError<std::invalid_argument>([&] { loaded[0]->addMember("Ivan"); });
    check(loaded[0]->tasks().size() == 1 && loaded[0]->tasks().front().assignee == "Anna",
          "Task assignment was lost.");
    check(loaded[0]->tasks().front().status == TaskStatus::Done, "Done status was lost.");
    check(loaded[1]->tasks().size() == 1 && loaded[1]->tasks().front().assignee.empty(),
          "An unassigned task was lost.");
    check(loaded[1]->tasks().front().status == TaskStatus::InProgress, "In-progress status was lost.");

    saveProjects(file, {});
    check(loadProjects(file).empty(), "Saving an empty list did not replace the old file.");
}

// Check that broken data files are rejected.
void malformedFiles() {
    TestFolder temp;
    const auto file = temp.folder / "broken.txt";
    const char* invalidFiles[] = {
        "Wrong header\n",
        "SPMS 1\nPROJECT team \"Robot\"\n",
        "SPMS 1\nPROJECT other \"Robot\"\nEND\n",
        "SPMS 1\nPROJECT team Robot\nEND\n",
        "SPMS 1\nPROJECT team \"Robot\" trailing\nEND\n",
        "SPMS 1\nPROJECT team \"Robot\"\nTASK 3 \"CAD\" \"\"\nEND\n",
        "SPMS 1\nMEMBER \"Anna\"\n"
    };
    for (const char* content : invalidFiles) {
        std::ofstream(file) << content;
        expectError<std::runtime_error>([&] { loadProjects(file); });
    }
}

// Check that the project file can use Windows line endings.
void windowsLineEndings() {
    TestFolder temp;
    const auto file = temp.folder / "projects.txt";
    std::ofstream(file, std::ios::binary) << "SPMS 1\r\nPROJECT team \"Robot\"\r\nEND\r\n";
    check(loadProjects(file).size() == 1, "Could not read a file with CRLF line endings.");
}

// Check that a failed save leaves the old target in place.
void saveFailure() {
    TestFolder temp;
    const auto blocked = temp.folder / "target";
    std::filesystem::create_directory(blocked);
    expectError<std::filesystem::filesystem_error>([&] { saveProjects(blocked, {}); });
    check(std::filesystem::is_directory(blocked), "Failed save changed the target.");
    check(!std::filesystem::exists(temp.folder / "target.tmp"), "Failed save left a temporary file.");
    expectError<std::runtime_error>([&] { saveProjects(temp.folder / "missing" / "target", {}); });
}
}

// Run all tests and report which ones passed.
int main() {
    struct Test {
        const char* name;
        void (*run)();
    };
    const Test tests[] = {
        {"project names", projectNames},
        {"individual member limit", individualMemberLimit},
        {"team members", teamMembers},
        {"task progress", taskProgress},
        {"invalid task changes", invalidTaskChanges},
        {"removed member assignments", removedMemberAssignments},
        {"save and load", saveAndLoad},
        {"malformed files", malformedFiles},
        {"Windows line endings", windowsLineEndings},
        {"save failure", saveFailure}
    };
    int failures = 0;
    for (const Test& test : tests) {
        try {
            test.run();
            std::cout << "PASS: " << test.name << '\n';
        } catch (const std::exception& error) {
            std::cerr << "FAIL: " << test.name << ": " << error.what() << '\n';
            ++failures;
        }
    }
    return failures == 0 ? 0 : 1;
}
