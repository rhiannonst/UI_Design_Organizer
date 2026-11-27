#include <exception>
#include <filesystem>
#include <iostream>
#include <regex>
#include <string>
#include <vector>
#include <unordered_map>
#include <Windows.h>
#include <winuser.h>

#ifndef char_type
#define char_type char
#endif
#define buffer_size 1024

namespace directory {
    using regex = std::basic_regex<char_type>;
    using string = std::basic_string<char_type>;

    class action;

    struct info {
        OVERLAPPED overlap;
        HANDLE directory;
        alignas(DWORD) BYTE buffer[buffer_size];
        DWORD notify_filter;
        BOOL watch_subtree;
        action* action;
    };
    class rule {
    public:
        virtual bool check(std::string file) = 0;
    };
    class action {
    public:
        std::string source;
        std::string destination;
        std::vector<rule*> rules;

        info* directory_info;
    public:
        action(std::string source, std::string destination, HANDLE source_handle) : 
        source(source), 
        destination(destination) {
            directory_info = reinterpret_cast<info*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(info)));
            // directory_info = new info;
            directory_info->directory = source_handle;
        }
        // add a file matching rule
        void add_rule(rule* new_rule) {
            std::cout << "adding rule to " << source << "\n";
            rules.push_back(new_rule);
            std::cout << "added rule\n";
        }
        // check a file against the rules
        void apply_to(std::string file) {
            std::cout << "applying rules to file " << file << "\n";
            std::cout << source << "\n";
            for (rule* rule : rules) {
                std::cout << "trying rule\n";
                if (rule->check(file)) {
                    std::cout << "match found, moving file\n";
                    std::filesystem::rename(source + "/" + file, destination + "/" + file);
                    return;
                }
            }
            std::cout << "file did not match any rules\n";
        }
        // callback function
        static void CALLBACK callback(DWORD error, DWORD bytes, LPOVERLAPPED overlap) {
            // the LPOVERLAPPED here is the pointer we sent in ReadDirectoryChangesW, so by making the first element of
            // the info struct a OVERLAPPED, we can reinterpret the pointer we receive and obtain a link to all our other data.
            // this is great because the callback function has a set signature so we can't pass additional data to it.
            info* directory = reinterpret_cast<info*>(overlap);
            PFILE_NOTIFY_INFORMATION change;
            size_t offset = 0;
            char* file_name = new char[MAX_PATH];
            if (!bytes) return;
            if (!error) {
                do {
                    change = reinterpret_cast<PFILE_NOTIFY_INFORMATION>(directory->buffer + offset);
                    offset += change->NextEntryOffset;
    
                    size_t file_name_length = WideCharToMultiByte(CP_ACP, 0, change->FileName, change->FileNameLength / sizeof(WCHAR), file_name, MAX_PATH - 1, NULL, NULL);
                    file_name[file_name_length] = '\0';
                    switch (change->Action) {
                    case FILE_ACTION_ADDED:
                    case FILE_ACTION_MODIFIED:
                    case FILE_ACTION_RENAMED_NEW_NAME:
                        directory->action->apply_to(file_name);
                    default:
                        break;
                    }
                } while (change->NextEntryOffset != 0);
                delete[] file_name;
            }
            directory->action->update();
        }
        // update to reflect most recent folder changes
        bool update() {
            std::cout << "updating changelog for " << source << "\n";
            return ReadDirectoryChangesW(
                directory_info->directory,
                directory_info->buffer,
                sizeof(directory_info->buffer),
                directory_info->watch_subtree,
                directory_info->notify_filter,
                NULL,
                &directory_info->overlap,
                callback);
        }
    };
    class listener {
    public:
        std::unordered_map<std::string, action> actions;
    public:
        // create an action for a specified folder
        void add_action(std::string source, std::string destination, BOOL watch_subtree, DWORD notify_filter = FILE_NOTIFY_CHANGE_FILE_NAME) {
            std::cout << "adding new action: '" << source << "' -> '" << destination << "'\n";
            action& new_action = actions.insert({
                source,
                action(
                    source,
                    destination,
                    CreateFile(
                        source.c_str(), 
                        FILE_LIST_DIRECTORY,
                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL,
                        OPEN_EXISTING,
                        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
                        NULL
            ))}).first->second;
            if (new_action.directory_info->directory != INVALID_HANDLE_VALUE) {
                new_action.directory_info->action = &new_action;
                new_action.directory_info->overlap.hEvent = CreateEvent(NULL, true, false, NULL);
                new_action.directory_info->notify_filter = notify_filter;
                new_action.directory_info->watch_subtree = watch_subtree;
                if (!new_action.update()) {
                    std::cout << "action creation failed, cleaning up: " << GetLastError() << "\n";
                    CloseHandle(new_action.directory_info->directory);
                    CloseHandle(new_action.directory_info->overlap.hEvent);
                    HeapFree(GetProcessHeap(), NULL, new_action.directory_info);
                    // delete new_action.directory_info;
                    actions.erase(source);
                    throw std::exception("action creation failed: couldn't read directory");
                }
                std::cout << "action created\n";
                return;
            }
            throw std::exception("action creation failed: couldn't obtain handle");
        }
        // it waits
        void update() {
            SleepEx(INFINITE, true);
        }
    };
};