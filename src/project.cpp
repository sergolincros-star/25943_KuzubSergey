#include "project.h"

#include <algorithm>
#include <stdexcept>

namespace {
// Reject blank text and line breaks.
void validateText(const std::string& text) {
    if (text.find_first_not_of(" \t") == std::string::npos ||
        text.find_first_of("\r\n") != std::string::npos) {
        throw std::invalid_argument("Enter non-empty text on one line.");
    }
}
}

// Create a project with a title.
Project::Project(const std::string& title) {
    rename(title);
}

// Return the project title.
const std::string& Project::title() const {
    return title_;
}

// Check and set the new project title.
void Project::rename(const std::string& title) {
    validateText(title);
    title_ = title;
}

// Return the list of project members.
const std::vector<std::string>& Project::members() const {
    return members_;
}

// Add a member after checking the name, duplicates, and the project limit.
// Template Method: Each project type sets its own member limit.
void Project::addMember(const std::string& name) {
    validateText(name);
    if (std::find(members_.begin(), members_.end(), name) != members_.end()) {
        throw std::invalid_argument("This member is already in the project.");
    }
    if (memberLimitReached()) {
        throw std::invalid_argument("An individual project can have only one member.");
    }
    members_.push_back(name);
}

// Remove a member and clear their task assignments.
void Project::removeMember(std::size_t index) {
    const std::string& name = members_.at(index);
    // Keep the tasks and clear assignments to the removed member.
    for (Task& task : tasks_) {
        if (task.assignee == name) {
            task.assignee.clear();
        }
    }
    members_.erase(members_.begin() + index);
}

// Return the list of project tasks.
const std::vector<Task>& Project::tasks() const {
    return tasks_;
}

// Check the task title, assignee, and status.
void Project::validateTask(const Task& task) const {
    validateText(task.title);
    if (!task.assignee.empty() &&
        std::find(members_.begin(), members_.end(), task.assignee) == members_.end()) {
        throw std::invalid_argument("Choose a member of this project.");
    }
    switch (task.status) {
    case TaskStatus::Todo:
    case TaskStatus::InProgress:
    case TaskStatus::Done:
        return;
    }
    throw std::invalid_argument("Unknown task status.");
}

// Check the new task and add it to the project.
void Project::addTask(const Task& task) {
    validateTask(task);
    tasks_.push_back(task);
}

// Replace the task at the given position.
void Project::updateTask(std::size_t index, const Task& task) {
    validateTask(task);
    tasks_.at(index) = task;
}

// Remove the task at the given position.
void Project::removeTask(std::size_t index) {
    if (index >= tasks_.size()) {
        throw std::out_of_range("Choose a task.");
    }
    tasks_.erase(tasks_.begin() + index);
}

// Count the tasks with the Done status.
std::size_t Project::completedTasks() const {
    return std::count_if(tasks_.begin(), tasks_.end(), [](const Task& task) {
        return task.status == TaskStatus::Done;
    });
}

// Return the individual project type.
ProjectType IndividualProject::type() const {
    return ProjectType::Individual;
}

// Check if the one place in the project is taken.
bool IndividualProject::memberLimitReached() const {
    return !members().empty();
}

// Return the team project type.
ProjectType TeamProject::type() const {
    return ProjectType::Team;
}

// Allow more members because a team has no member limit.
bool TeamProject::memberLimitReached() const {
    return false;
}
