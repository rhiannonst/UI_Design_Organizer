#include <exception>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
#include <unordered_map>
#include <Windows.h>
#include <winuser.h>

#define buffer_size 1024

namespace directory {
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
        virtual void apply(std::string source, std::string file) = 0;
        virtual void serialise(std::ofstream& output) = 0;
    };
    class action {
    public:
        std::string source;
        std::unordered_map<std::string, rule*> rules;

        info* directory_info;

        action(std::string source, HANDLE source_handle) : 
        source(source) {
            directory_info = reinterpret_cast<info*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(info)));
            // directory_info = new info;
            directory_info->directory = source_handle;
        }
        // add a file matching rule
        void add_rule(std::string name, rule* rule) {
            rules.insert(std::make_pair(name, rule));
        }
        // remove a file matching rule
        void remove_rule(std::string name) {
            rules.erase(name);
        }
        // check a file against the rules
        void apply_to(std::string file) {
            std::cout << "running check\n";
            for (std::pair<std::string, rule*> rule : rules) {
                std::cout << "checking rule '" + rule.first + "'\n";
                if (rule.second->check(file)) {
                    rule.second->apply(source, file);
                    return;
                }
            }
            std::cout << "no rules matched " + source + "/" + file + "\n";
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
            directory->action->update(false);
        }
        // update to reflect most recent folder changes
        bool update(bool clear) {
            return ReadDirectoryChangesW(
                directory_info->directory,
                directory_info->buffer,
                sizeof(directory_info->buffer),
                directory_info->watch_subtree,
                directory_info->notify_filter,
                NULL,
                &directory_info->overlap,
                clear ? 0 : callback);
        }
    };
    class listener {
    public:
        std::unordered_map<std::string, action> actions;

        // create an action for a specified folder
        void add_action(std::string source, BOOL watch_subtree, DWORD notify_filter = FILE_NOTIFY_CHANGE_FILE_NAME) {
            action& new_action = actions.insert({
                source,
                action(
                    source,
                    CreateFileA(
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
                if (!new_action.update(false)) {
                    std::cout << "action creation failed, cleaning up: " << GetLastError() << "\n";
                    CloseHandle(new_action.directory_info->directory);
                    CloseHandle(new_action.directory_info->overlap.hEvent);
                    HeapFree(GetProcessHeap(), NULL, new_action.directory_info);
                    // delete new_action.directory_info;
                    actions.erase(source);
                    throw std::runtime_error("action creation failed: couldn't read directory");
                    //throw std::exception();
                }
                std::cout << "action created\n";
                return;
            }
            throw std::runtime_error("action creation failed: couldn't obtain handle");
            //throw std::exception();
        }
        // remove an action for a specified folder
        void remove_action(std::string source) {
            action& action = actions.at(source);
            CancelIo(action.directory_info->directory);
            action.update(true);
            if (!HasOverlappedIoCompleted(&action.directory_info->overlap)) {
                SleepEx(5, true);
            }
            CloseHandle(action.directory_info->overlap.hEvent);
            CloseHandle(action.directory_info->directory);
            HeapFree(GetProcessHeap(), NULL, action.directory_info);
            actions.erase(source);
        }
        // it waits
        void update() {
            SleepEx(INFINITE, true);
        }
        // serialise state to disk
        void serialise(std::ofstream& output) {
            for (std::pair<std::string, action> action : actions) {
                output
                    << action.second.source.length()
                    << action.second.source
                    << action.second.directory_info->watch_subtree
                    << action.second.directory_info->notify_filter;
                for (std::pair<std::string, rule*> rule : action.second.rules) {
                    rule.second->serialise(output);
                }
            }
        }
    };
};