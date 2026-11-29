#include "directory_listener.hpp"
#include <regex>
//#include <thread>
#include <filesystem>
#include <span>

// Simple prototype filetype lists
const std::string filetypes_docs[] = {
    ".doc",
    ".docx",
    ".pdf",
    ".txt",
    ".rtf"
};
const std::string filetypes_images[] = {
    ".png",
    ".jpg",
    ".jpeg",
    ".gif",
    ".svg",
    ".webp",
    ".heic"
};
const std::string filetypes_videos[] = {
    ".mp4",
    ".mov"
};

// filetype sorting rule

class filetype_rule : public directory::rule {
private:
    std::span<const std::string> types;
public:
    filetype_rule(std::span<const std::string> types, std::string destination) : rule(destination), types(types) {}
    virtual bool check(std::string file) override {
        for (const std::string& type : types) {
            if (file.ends_with(type)) {
                return true;
            }
        }
        return false;
    }
};

// usage example

// demonstration rule
class regex_rule : public directory::rule {
private:
    std::regex regex;
public:
    regex_rule(std::string regex, std::string destination) : rule(destination), regex(regex) {}
    virtual bool check(std::string file) override {
        return std::regex_match(file, regex);
    }
};

static inline directory::listener listener;

// you can use a seperate thread to not block the main thread.
// useful for gui
// void listener_function(directory::listener* listener) {
//     while (true) {
//         listener->update();
//     }
// }
// static std::thread listener_thread(listener_function, &listener);


//Simple prototype init (file extension sorting) 
void simple_prototype_init() {
    std::filesystem::create_directory(std::string("./move_to") + "/Documents");
    std::filesystem::create_directory(std::string("./move_to") + "/Images");
    std::filesystem::create_directory(std::string("./move_to") + "/Videos");

    listener.add_action("./move_from", false);
    listener.actions.at("./move_from").add_rule(new filetype_rule(filetypes_docs, std::string("./move_to") + "/Documents"));
    listener.actions.at("./move_from").add_rule(new filetype_rule(filetypes_images, std::string("./move_to") + "/Images"));
    listener.actions.at("./move_from").add_rule(new filetype_rule(filetypes_videos, std::string("./move_to") + "/Videos"));

}

int main() {
    //Simple prototype init (file extension sorting) 
    simple_prototype_init();

    //listener.add_action("./move_from", false);
    //listener.actions.at("./move_from").add_rule(new regex_rule(".*", "./move_to"));

    while (true) {
        listener.update();
    }
}