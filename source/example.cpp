#include "directory_listener.hpp"
#include <regex>
//#include <thread>

// usage example

// demonstration rule
class regex_rule : public directory::rule {
private:
    std::string name;
    std::regex regex;
public:
    regex_rule(std::string regex) : name(regex), regex(regex) {}
    virtual bool check(std::string file) override {
        return std::regex_match(file, regex);
    }
    virtual void serialise(std::ofstream& output) override {
        output
            << "regexrule"
            << name.length()
            << name;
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


int main() {
    listener.add_action("./move_from", "./move_to", false);
    listener.actions.at("./move_from").add_rule(".*", new regex_rule(".*"));

    while (true) {
        listener.update();
    }
}