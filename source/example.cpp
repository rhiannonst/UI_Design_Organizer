#include "directory_listener.hpp"
#include <filesystem>
#include <regex>
#include <span>
//#include <thread>

// usage example

// changed filetype_rule to fit new format
const std::string document_types[] = {
    ".doc",
    ".docx",
    ".pdf",
    ".txt",
    ".rtf"
};

class filetype_rule : public directory::rule {
private:
    std::span<const std::string> types;
    std::string destination;
public:
    filetype_rule(std::span<const std::string> types, std::string destination) : types(types), destination(destination) {}
    virtual bool check(std::string file) override {
        for (const std::string& type : types) {
            if (file.ends_with(type)) {
                return true;
            }
        }
        return false;
    }
    virtual void apply(std::string source, std::string file, unsigned long action) override {
        std::cout << "success! moving " + source + "/" + file + " to " + destination + "/" + file + "\n";
        std::filesystem::rename(source + "/" + file, destination + "/" + file);
    }
    virtual void serialise(std::ofstream& output) override {}
};

// example general purpose rule
class regex_rule : public directory::rule {
private:
    std::regex regex;
    std::string destination;
public:
    regex_rule(std::string regex, std::string destination) : regex(regex), destination(destination) {}
    virtual bool check(std::string file) override {
        return std::regex_search(file, regex);
    }
    virtual void apply(std::string source, std::string file, unsigned long action) override {
        std::cout << "success! moving " + source + "/" + file + " to " + destination + "/" + file + "\n";
        std::filesystem::rename(source + "/" + file, destination + "/" + file);
    }
    virtual void serialise(std::ofstream& output) override {}
};

static inline directory::listener listener;

int main() {
    directory::action* new_action = listener.add_action("./move_from", false);
    new_action->add_rule("move any .file", new regex_rule("\\.file", "./move_to"));
    new_action->add_rule("move documents", new filetype_rule(document_types, "./move_to/documents"));

    while (true) {}
}