#pragma once

#include "project.h"

#include <filesystem>
#include <memory>

// A list that can hold both types of project.
using ProjectList = std::vector<std::unique_ptr<Project>>;

ProjectList loadProjects(const std::filesystem::path& file);
void saveProjects(const std::filesystem::path& file, const ProjectList& projects);
