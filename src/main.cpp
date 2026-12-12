/// @file
/// @brief Windows interface and program entry point.

#define NOMINMAX
#include <windows.h>

#include "storage.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {
constexpr wchar_t windowTitle[] = L"Student Project Management";
constexpr wchar_t windowClass[] = L"StudentProjectsWindow";
const wchar_t* statusNames[] = {L"To do", L"In progress", L"Done"};

enum ControlId {
    Projects = 100, Members, Tasks, ProjectTitle, ProjectTypeBox, MemberName,
    TaskTitle, Assignee, Status, AddProject, RenameProject, DeleteProject,
    AddMember, RemoveMember, AddTask, UpdateTask, DeleteTask, Save
};

/// @brief Change UTF-8 text to the format used by Windows controls.
std::wstring toWide(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    const int bytes = static_cast<int>(text.size());
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), bytes, nullptr, 0);
    if (length == 0) {
        throw std::runtime_error("The project file contains invalid UTF-8 text.");
    }
    std::wstring result(length, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), bytes, result.data(), length);
    return result;
}

/// @brief Change text from Windows controls to UTF-8.
std::string toUtf8(const std::wstring& text) {
    if (text.empty()) {
        return {};
    }
    const int length = static_cast<int>(text.size());
    const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), length,
                                          nullptr, 0, nullptr, nullptr);
    if (bytes == 0) {
        throw std::runtime_error("Cannot convert the entered text.");
    }
    std::string result(bytes, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), length,
                        result.data(), bytes, nullptr, nullptr);
    return result;
}

/// @brief Show the error message in a dialog.
void showError(HWND window, const std::exception& error) {
    std::wstring message;
    try {
        message = toWide(error.what());
    } catch (const std::runtime_error&) {
        message = L"The operation failed. Check that the project folder can be read and written.";
    }
    MessageBoxW(window, message.c_str(), windowTitle, MB_OK | MB_ICONERROR);
}

/// @brief Find the data file next to the program.
std::filesystem::path projectFile() {
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        throw std::runtime_error("Cannot find the application folder.");
    }
    return std::filesystem::path(path).parent_path() / "projects.txt";
}

/// @brief Use the sample when there is no saved project file.
ProjectList loadInitialProjects(const std::filesystem::path& file) {
    if (std::filesystem::exists(file)) {
        return loadProjects(file);
    }
    return loadProjects(file.parent_path() / "default-projects.txt");
}

/// @brief Keeps two windows from editing the same project file.
class ProjectFileLock {
public:
    /// @brief Lock the data file for this window.
    explicit ProjectFileLock(std::filesystem::path file) {
        file += L".lock";
        // One window can edit this project file at a time.
        handle_ = CreateFileW(file.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, OPEN_ALWAYS,
                              FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (handle_ == INVALID_HANDLE_VALUE) {
            throw std::runtime_error("Cannot open the project folder for editing. Check for another open window.");
        }
    }

    /// @brief Release the lock when this window closes.
    ~ProjectFileLock() {
        CloseHandle(handle_);
    }

    /// @brief Stop the lock from being copied to a new object.
    ProjectFileLock(const ProjectFileLock&) = delete;
    // Stop one lock from being copied over another.
    ProjectFileLock& operator=(const ProjectFileLock&) = delete;

private:
    HANDLE handle_;
};

/// @brief Runs the main window and handles user actions.
class App {
public:
    /// @brief Lock the data file and load the saved projects.
    explicit App(std::filesystem::path file)
        : file_(std::move(file)), fileLock_(file_), projects_(loadInitialProjects(file_)) {}

    /// @brief Open the main window and wait for Windows messages.
    int run(HINSTANCE instance, int show) {
        WNDCLASSW window{};
        window.lpfnWndProc = windowProc;
        window.hInstance = instance;
        window.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        window.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
        window.lpszClassName = windowClass;
        if (!RegisterClassW(&window)) {
            throw std::runtime_error("Cannot register the application window.");
        }
        constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        RECT size{0, 0, 804, 482};
        AdjustWindowRect(&size, style, FALSE);
        HWND handle = CreateWindowW(windowClass, windowTitle, style, CW_USEDEFAULT, CW_USEDEFAULT,
                                    size.right - size.left, size.bottom - size.top, nullptr,
                                    nullptr, instance, this);
        if (!handle) {
            throw std::runtime_error("Cannot create the application window.");
        }
        ShowWindow(handle, show);

        MSG message{};
        BOOL result;
        while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
            if (!IsDialogMessageW(handle, &message)) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }
        return result < 0 ? 1 : static_cast<int>(message.wParam);
    }

private:
    /// @brief Send Windows messages to the right part of the app.
    static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_NCCREATE) {
            auto* details = reinterpret_cast<CREATESTRUCTW*>(lParam);
            auto* app = static_cast<App*>(details->lpCreateParams);
            app->window_ = window;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        }
        auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (!app) {
            return DefWindowProcW(window, message, wParam, lParam);
        }

        try {
            switch (message) {
            case WM_CREATE:
                app->createControls();
                app->showProjects(app->projects_.empty() ? -1 : 0);
                return 0;
            case WM_COMMAND:
                app->handleCommand(LOWORD(wParam), HIWORD(wParam));
                return 0;
            case WM_CLOSE:
                app->close();
                return 0;
            case WM_DESTROY:
                PostQuitMessage(0);
                return 0;
            }
        } catch (const std::exception& error) {
            showError(window, error);
            return message == WM_CREATE ? -1 : 0;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }

    /// @brief Find a control by its ID.
    HWND control(int id) const {
        return GetDlgItem(window_, id);
    }

    /// @brief Send a Windows message to a control.
    LRESULT send(int id, UINT message, WPARAM wParam = 0, LPARAM lParam = 0) const {
        return SendMessageW(control(id), message, wParam, lParam);
    }

    /// @brief Add a line of text to a list or drop-down box.
    void addItem(int id, UINT message, const std::wstring& text) {
        send(id, message, 0, reinterpret_cast<LPARAM>(text.c_str()));
    }

    /// @brief Read text from an input box as UTF-8.
    std::string input(int id) const {
        const int length = GetWindowTextLengthW(control(id));
        std::wstring text(length + 1, L'\0');
        const int written = GetWindowTextW(control(id), text.data(), length + 1);
        text.resize(written);
        return toUtf8(text);
    }

    /// @brief Create a control and set its font.
    HWND createControl(const wchar_t* kind, const wchar_t* text, DWORD style, int id,
                       int x, int y, int width, int height) {
        HWND handle = CreateWindowW(kind, text, WS_CHILD | WS_VISIBLE | style, x, y, width, height,
                                    window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                    GetModuleHandleW(nullptr), nullptr);
        if (!handle) {
            throw std::runtime_error("Cannot create a window control.");
        }
        SendMessageW(handle, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
        return handle;
    }

    /// @brief Add all the lists, input boxes, and buttons to the window.
    void createControls() {
        constexpr DWORD list = WS_TABSTOP | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT;
        constexpr DWORD edit = WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL;
        constexpr DWORD combo = WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST;
        createControl(L"STATIC", L"Projects", 0, 0, 16, 12, 236, 20);
        createControl(L"STATIC", L"Members", 0, 0, 266, 12, 188, 20);
        createControl(L"STATIC", L"Tasks", 0, 0, 468, 12, 320, 20);
        createControl(L"LISTBOX", L"", list, Projects, 16, 36, 236, 228);
        createControl(L"LISTBOX", L"", list, Members, 266, 36, 188, 228);
        createControl(L"LISTBOX", L"", list, Tasks, 468, 36, 320, 228);

        createControl(L"STATIC", L"Project title", 0, 0, 16, 280, 236, 20);
        createControl(L"EDIT", L"", edit, ProjectTitle, 16, 302, 236, 24);
        createControl(L"STATIC", L"New project type", 0, 0, 16, 334, 236, 18);
        createControl(L"COMBOBOX", L"", combo, ProjectTypeBox, 16, 354, 236, 140);
        addItem(ProjectTypeBox, CB_ADDSTRING, L"Individual");
        addItem(ProjectTypeBox, CB_ADDSTRING, L"Team");
        send(ProjectTypeBox, CB_SETCURSEL, 0);
        createControl(L"BUTTON", L"Add", WS_TABSTOP, AddProject, 16, 392, 72, 28);
        createControl(L"BUTTON", L"Rename", WS_TABSTOP, RenameProject, 96, 392, 72, 28);
        createControl(L"BUTTON", L"Delete", WS_TABSTOP, DeleteProject, 176, 392, 76, 28);

        createControl(L"STATIC", L"Member name", 0, 0, 266, 280, 188, 20);
        createControl(L"EDIT", L"", edit, MemberName, 266, 302, 188, 24);
        createControl(L"BUTTON", L"Add", WS_TABSTOP, AddMember, 266, 334, 90, 28);
        createControl(L"BUTTON", L"Remove", WS_TABSTOP, RemoveMember, 364, 334, 90, 28);

        createControl(L"STATIC", L"Task title", 0, 0, 468, 280, 320, 20);
        createControl(L"EDIT", L"", edit, TaskTitle, 468, 302, 320, 24);
        createControl(L"STATIC", L"Assignee", 0, 0, 468, 334, 182, 18);
        createControl(L"STATIC", L"Status", 0, 0, 658, 334, 130, 18);
        createControl(L"COMBOBOX", L"", combo, Assignee, 468, 354, 182, 180);
        createControl(L"COMBOBOX", L"", combo, Status, 658, 354, 130, 140);
        for (const wchar_t* name : statusNames) {
            addItem(Status, CB_ADDSTRING, name);
        }
        createControl(L"BUTTON", L"Add", WS_TABSTOP, AddTask, 468, 392, 100, 28);
        createControl(L"BUTTON", L"Update", WS_TABSTOP, UpdateTask, 578, 392, 100, 28);
        createControl(L"BUTTON", L"Delete", WS_TABSTOP, DeleteTask, 688, 392, 100, 28);

        progress_ = createControl(L"STATIC", L"", 0, 0, 16, 445, 530, 22);
        createControl(L"BUTTON", L"Save", WS_TABSTOP, Save, 668, 438, 120, 32);
    }

    /// @brief Return the selected row number, or -1 if no row is selected.
    int selection(int id) const {
        return static_cast<int>(send(id, LB_GETCURSEL));
    }

    /// @brief Get the project selected in the list.
    Project* selectedProject() const {
        const int index = selection(Projects);
        return index < 0 ? nullptr : projects_.at(index).get();
    }

    /// @brief Fill the project list and select the given row.
    void showProjects(int selected) {
        send(Projects, LB_RESETCONTENT);
        for (const auto& project : projects_) {
            const auto kind = project->type() == ProjectType::Individual ? L"Individual" : L"Team";
            addItem(Projects, LB_ADDSTRING, toWide(project->title()) + L"  (" + kind + L")");
        }
        send(Projects, LB_SETCURSEL, selected);
        showProject();
    }

    /// @brief Show the title, members, and tasks of the selected project.
    void showProject() {
        Project* project = selectedProject();
        SetWindowTextW(control(ProjectTitle), project ? toWide(project->title()).c_str() : L"");
        SetWindowTextW(control(MemberName), L"");
        send(Members, LB_RESETCONTENT);
        send(Assignee, CB_RESETCONTENT);
        addItem(Assignee, CB_ADDSTRING, L"Unassigned");
        if (project) {
            for (const auto& member : project->members()) {
                addItem(Members, LB_ADDSTRING, toWide(member));
                addItem(Assignee, CB_ADDSTRING, toWide(member));
            }
        }
        showTasks(-1);
    }

    /// @brief Fill the task list and show the selected task.
    void showTasks(int selected) {
        send(Tasks, LB_RESETCONTENT);
        Project* project = selectedProject();
        if (project) {
            for (const Task& task : project->tasks()) {
                std::wstring row = toWide(task.title) + L"  [" + statusNames[static_cast<int>(task.status)] + L"]";
                if (!task.assignee.empty()) {
                    row += L"  - " + toWide(task.assignee);
                }
                addItem(Tasks, LB_ADDSTRING, row);
            }
        }
        send(Tasks, LB_SETCURSEL, selected);
        showTask();
        refreshButtons();
    }

    /// @brief Put the selected task in the input boxes.
    void showTask() {
        Project* project = selectedProject();
        const int index = selection(Tasks);
        if (!project || index < 0) {
            SetWindowTextW(control(TaskTitle), L"");
            send(Assignee, CB_SETCURSEL, 0);
            send(Status, CB_SETCURSEL, 0);
            return;
        }

        const Task& task = project->tasks().at(index);
        SetWindowTextW(control(TaskTitle), toWide(task.title).c_str());
        auto assignee = std::find(project->members().begin(), project->members().end(), task.assignee);
        int memberIndex = 0;
        if (assignee != project->members().end()) {
            memberIndex = static_cast<int>(assignee - project->members().begin()) + 1;
        }
        send(Assignee, CB_SETCURSEL, memberIndex);
        send(Status, CB_SETCURSEL, static_cast<int>(task.status));
    }

    /// @brief Read a task from the title, assignee, and status controls.
    Task taskFromControls(const Project& project) const {
        const auto member = send(Assignee, CB_GETCURSEL);
        const auto status = send(Status, CB_GETCURSEL);
        const std::string assignee = member > 0 ? project.members().at(member - 1) : "";
        return {input(TaskTitle), assignee, static_cast<TaskStatus>(status)};
    }

    /// @brief Update the buttons, task count, and unsaved changes message.
    void refreshButtons() {
        Project* project = selectedProject();
        for (int id : {RenameProject, DeleteProject, MemberName, AddMember,
                       TaskTitle, Assignee, Status, AddTask}) {
            EnableWindow(control(id), project != nullptr);
        }
        EnableWindow(control(RemoveMember), selection(Members) >= 0);
        EnableWindow(control(UpdateTask), selection(Tasks) >= 0);
        EnableWindow(control(DeleteTask), selection(Tasks) >= 0);
        EnableWindow(control(Save), dirty_);
        std::wstring text;
        if (project) {
            text = L"Completed tasks: " + std::to_wstring(project->completedTasks()) +
                   L" / " + std::to_wstring(project->tasks().size());
        }
        if (dirty_) {
            text += project ? L"   |   Unsaved changes" : L"Unsaved changes";
        }
        SetWindowTextW(progress_, text.c_str());
    }

    /// @brief Handle a list selection or a button click.
    void handleCommand(int id, int notification) {
        if (notification == LBN_SELCHANGE) {
            if (id == Projects) {
                showProject();
            } else if (id == Tasks) {
                showTask();
            }
            refreshButtons();
            return;
        }
        if (notification != BN_CLICKED) {
            return;
        }

        const int projectIndex = selection(Projects);
        if (id == AddProject) {
            if (send(ProjectTypeBox, CB_GETCURSEL) == 0) {
                projects_.push_back(std::make_unique<IndividualProject>(input(ProjectTitle)));
            } else {
                projects_.push_back(std::make_unique<TeamProject>(input(ProjectTitle)));
            }
            dirty_ = true;
            showProjects(static_cast<int>(projects_.size()) - 1);
        } else if (id == Save) {
            save();
        } else if (Project* project = selectedProject()) {
            editProject(*project, projectIndex, id);
        }
    }

    /// @brief Make the requested change to the selected project.
    void editProject(Project& project, int projectIndex, int id) {
        const int taskIndex = selection(Tasks);
        const int memberIndex = selection(Members);
        switch (id) {
        case RenameProject:
            project.rename(input(ProjectTitle));
            dirty_ = true;
            showProjects(projectIndex);
            break;
        case DeleteProject:
            if (MessageBoxW(window_, L"Delete this project and its tasks?", windowTitle,
                            MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
                projects_.erase(projects_.begin() + projectIndex);
                dirty_ = true;
                showProjects(projects_.empty() ? -1 : 0);
            }
            break;
        case AddMember:
            project.addMember(input(MemberName));
            dirty_ = true;
            showProject();
            break;
        case RemoveMember:
            if (memberIndex >= 0) {
                project.removeMember(memberIndex);
                dirty_ = true;
                showProject();
            }
            break;
        case AddTask:
            project.addTask(taskFromControls(project));
            dirty_ = true;
            showTasks(static_cast<int>(project.tasks().size()) - 1);
            break;
        case UpdateTask:
            if (taskIndex >= 0) {
                project.updateTask(taskIndex, taskFromControls(project));
                dirty_ = true;
                showTasks(taskIndex);
            }
            break;
        case DeleteTask:
            if (taskIndex >= 0) {
                project.removeTask(taskIndex);
                dirty_ = true;
                showTasks(-1);
            }
            break;
        }
    }

    /// @brief Save all projects and clear the unsaved changes message.
    void save() {
        saveProjects(file_, projects_);
        dirty_ = false;
        refreshButtons();
    }

    /// @brief Ask about unsaved changes before closing the window.
    void close() {
        if (dirty_) {
            const int answer = MessageBoxW(window_, L"Save your changes before closing?", windowTitle,
                                           MB_YESNOCANCEL | MB_ICONQUESTION);
            if (answer == IDYES) {
                save();
            } else if (answer != IDNO) {
                return;
            }
        }
        DestroyWindow(window_);
    }

    HWND window_{};
    HWND progress_{};
    std::filesystem::path file_;
    ProjectFileLock fileLock_;
    ProjectList projects_;
    bool dirty_ = false;
};
}

/// @brief Start the app and show an error if it cannot open.
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    try {
        App app(projectFile());
        return app.run(instance, show);
    } catch (const std::exception& error) {
        showError(nullptr, error);
        return 1;
    }
}
