#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <Windows.h>
#include <winuser.h>

#define buffer_size 1024

namespace directory {
    class action;

    struct context {
        OVERLAPPED overlap;
        HANDLE directory;
        PTP_IO io;
        alignas(FILE_NOTIFY_INFORMATION) BYTE buffer[buffer_size];
        DWORD notify_filter;
        BOOL watch_subtree;
        action* action;
    };
    class rule {
    public:
        virtual bool check(std::string file) = 0;
        virtual void apply(std::string source, std::string file, unsigned long action) = 0;
        virtual void serialise(std::ofstream& output) = 0;
    };
    class action {
    public:
        std::string source;
        std::unordered_map<std::string, rule*> rules;
        context this_context;

        action(std::string source) : source(source) {}
        // add a file matching rule
        void add_rule(std::string name, rule* rule) {
            rules.insert(std::make_pair(name, rule));
        }
        // remove a file matching rule
        void remove_rule(std::string name) {
            rules.erase(name);
        }
        // check a file against the rules
        void apply_to(std::string file, unsigned long action) {
            std::cout << "running check\n";
            for (std::pair<std::string, rule*> pair : rules) {
                std::cout << "checking rule '" + pair.first + "'\n";
                rule* rule = pair.second;
                if (rule->check(file)) {
                    rule->apply(source, file, action);
                    return;
                }
            }
            std::cout << "no rules matched " + source + "/" + file + "\n";
        }
        // callback function
        static void CALLBACK callback(PTP_CALLBACK_INSTANCE instance, PVOID io_context, PVOID overlapped, ULONG result, ULONG_PTR bytes, PTP_IO io) {
            context* this_context = reinterpret_cast<context*>(io_context);
            if (result == ERROR_SUCCESS) {
                if (bytes) {
                    PFILE_NOTIFY_INFORMATION change;
                    size_t offset = 0;
                    char* file_name = new char[MAX_PATH];
                    do {
                        change = reinterpret_cast<PFILE_NOTIFY_INFORMATION>(this_context->buffer + offset);
                        offset += change->NextEntryOffset;
        
                        size_t file_name_length = WideCharToMultiByte(CP_ACP, 0, change->FileName, change->FileNameLength / sizeof(WCHAR), file_name, MAX_PATH - 1, NULL, NULL);
                        file_name[file_name_length] = '\0';
                        switch (change->Action) {
                        case FILE_ACTION_ADDED:
                        case FILE_ACTION_MODIFIED:
                        case FILE_ACTION_RENAMED_NEW_NAME:
                            this_context->action->apply_to(file_name, change->Action);
                        default:
                            break;
                        }
                    } while (change->NextEntryOffset != 0);
                    delete[] file_name;
                }
            }
            ZeroMemory(&this_context->overlap, sizeof(this_context->overlap));
            if (this_context->action->update() == false) {
                CancelThreadpoolIo(this_context->io);
            }
        }
        // update to reflect most recent folder changes
        bool update() {
            StartThreadpoolIo(this_context.io);
            return ReadDirectoryChangesW(
                this_context.directory,
                this_context.buffer,
                sizeof(this_context.buffer),
                this_context.watch_subtree,
                this_context.notify_filter,
                nullptr,
                &this_context.overlap,
                nullptr
            );
        }
    };
    class listener {
    public:
        std::unordered_map<std::string, action*> actions;

        // create an action for a specified folder
        action* add_action(std::string source, BOOL watch_subtree, DWORD notify_filter = FILE_NOTIFY_CHANGE_FILE_NAME) {
            action* new_action = new action(source);
            context& new_context = new_action->this_context;
            new_context.action = new_action;
            new_context.directory = CreateFileA(
                source.c_str(), 
                FILE_LIST_DIRECTORY,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                NULL,
                OPEN_EXISTING,
                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
                NULL
            );
            if (new_context.directory == INVALID_HANDLE_VALUE) {
                throw std::runtime_error("failed at directory handle creation");
            }
            new_context.io = CreateThreadpoolIo(new_context.directory, action::callback, &new_context, nullptr);
            if (new_context.io == NULL) {
                throw std::runtime_error("failed at threadpool creation");
            }
            new_context.watch_subtree = watch_subtree;
            new_context.notify_filter = notify_filter;
            ZeroMemory(&new_context.overlap, sizeof(new_context.overlap));
            if (new_action->update() == false) {
                throw std::runtime_error("failed at action update");
            }
            actions.insert(std::make_pair(source, new_action));
            return new_action;
        }
        // remove an action for a specified folder
        void remove_action(std::string source) {
            action* this_action = actions.at(source);
            context& this_context = this_action->this_context;
            CancelIoEx(this_context.directory, &this_context.overlap);
            WaitForThreadpoolIoCallbacks(this_context.io, true);
            CloseThreadpoolIo(this_context.io);
            CloseHandle(this_context.directory);
            delete this_action;
            actions.erase(source);
        }
        // serialise state to disk
        void serialise(std::ofstream& output) {
            for (std::pair<std::string, action*> pair : actions) {
                action* action = pair.second;
                output
                    << action->source.length()
                    << action->source
                    << action->this_context.watch_subtree
                    << action->this_context.notify_filter;
                for (std::pair<std::string, rule*> rule : action->rules) {
                    rule.second->serialise(output);
                }
                
            }
        }
    };
};