/// @file
/// @brief Project and task types.

#pragma once

#include <cstddef>
#include <string>
#include <vector>

/// @brief The two types of student project.
enum class ProjectType { Individual, Team };
/// @brief The possible states of a task.
enum class TaskStatus { Todo, InProgress, Done };

/// @brief A task in a student project.
struct Task {
    /// @brief The task title.
    std::string title;
    /// @brief The member assigned to the task. This can be empty.
    std::string assignee;
    /// @brief The current state of the task.
    TaskStatus status = TaskStatus::Todo;
};

/// @brief The base class for student projects.
class Project {
public:
    explicit Project(const std::string& title);
    /// @brief Let the correct project type be destroyed through a Project pointer.
    virtual ~Project() = default;
    /// @brief Return the type of this project.
    virtual ProjectType type() const = 0;

    const std::string& title() const;
    void rename(const std::string& title);

    const std::vector<std::string>& members() const;
    void addMember(const std::string& name);
    void removeMember(std::size_t index);

    const std::vector<Task>& tasks() const;
    void addTask(const Task& task);
    void updateTask(std::size_t index, const Task& task);
    void removeTask(std::size_t index);
    std::size_t completedTasks() const;

protected:
    /// @brief Check if the project is full.
    virtual bool memberLimitReached() const = 0;

private:
    void validateTask(const Task& task) const;

    std::string title_;
    std::vector<std::string> members_;
    std::vector<Task> tasks_;
};

/// @brief A project for one member.
class IndividualProject final : public Project {
public:
    using Project::Project;
    ProjectType type() const override;

protected:
    bool memberLimitReached() const override;
};

/// @brief A project that can have several members.
class TeamProject final : public Project {
public:
    using Project::Project;
    ProjectType type() const override;

protected:
    bool memberLimitReached() const override;
};
