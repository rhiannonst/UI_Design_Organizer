#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include <Windows.h>
#include <iostream>

//-----------------------------------------REFACTOR----------------------------
#include "directory_listener.hpp"
#include <filesystem>
#include <regex>
#include <span>
#include <thread>
#include <string>

// usage example
const char* env = std::getenv("USERPROFILE");//global username
std::string envString(env);

// changed filetype_rule to fit new format
const std::string document_types[] = {
    ".doc",
    ".docx",
    ".pdf",
    ".txt",
    ".rtf"
};
const std::string image_types[] = {
    ".png",
    ".jpg",
    ".jpeg",
    ".gif",
    ".webp",
    ".svg"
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

//bool create_directories( const std::filesystem::path& p, std::error_code& ec );
std::error_code ecDirExists;

/*void listener_function(directory::listener* listener) {
    while (true) {
        listener->update();
    }
}*/
//static std::thread listener_thread(listener_function, &listener); //defines the thread as global
//directory::listener* listener, must be passed in as param of listener_start() when dispatching more than 1 listener.

//to customize & dispatch on button click in different thread
bool listener_start(std::string filePath) {

    //VALIDITY CHECK HERE!
    std::filesystem::path testPath{filePath};
    if(!std::filesystem::exists(testPath)) {
        std::cout << "File directory does not exist" << std::endl;
        return false;
    }
    if(!std::filesystem::is_directory(filePath)){
        std::cout<< filePath + " is a invalid directory" << std::endl;
        return false;
    }
    directory::action* new_action= listener.add_action(filePath, false);
    //listener.add_action(filePath, false); //"/move_from", false);
    new_action->add_rule("move any .file", new regex_rule("\\.file", "./move_to"));

    std::filesystem::create_directory( filePath+"/images", ecDirExists);
    new_action->add_rule("move documents", new filetype_rule(document_types, filePath+"/documents"));
    /*if (listener.actions.contains("key")){
        listener.actions.at(filePath + "/move_from").add_rule("move any .file", new regex_rule("\\.file", filePath + "/move_to"));
        listener.actions.at(filePath + "/move_from").add_rule("move documents", new filetype_rule(document_types, filePath + "/move_to/documents"));
    }*/

    //single line to sort the entire document's / downloads folder into filetypes folders
    std::filesystem::create_directory( filePath+"/images", ecDirExists);
    new_action->add_rule("move images", new filetype_rule(image_types, filePath+"/images"));

    return true;
}

//keep around since know this one should always work, and if listener_start ever breaks deafult to test.
void listener_test() {
    listener.add_action("./move_from", false);
    if (listener.actions.contains("key")) {
        listener.actions.at("./move_from")->add_rule("move any .file", new regex_rule("\\.file", "./move_to"));
        listener.actions.at("./move_from")->add_rule("move documents", new filetype_rule(document_types, "./move_to/documents"));
    }
    //static std::thread listener_thread(listener_function, &listener);
    std::cout << "Running Test Listener" << std::endl;
}
//-----------------------------------------REFACTOR----------------------------

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::on_pushButton_run_clicked()
{
    std::cout << "pushed Sort Btn" << std::endl;
    std::string filePath = envString +"\\"+ ui->comboBox->currentText().toStdString();
    //std::string filePath = "C:/Users/Rhiannon%20Thomson/" + ui->comboBox->currentText().toStdString();
    std::cout << ui->comboBox->currentText().toStdString()
        + ", " + ui->comboBox_2->currentText().toStdString()
        + ", " + ui->comboBox_3->currentText().toStdString() << std::endl;

    if (listener_start(filePath) ) {
        std::cout << "listener generated for "+filePath << std::endl;
        //ui->pushButton_run->setPalette(); //set UI feedback
    }
    else{
        std::cout << "Listener not generated for "+filePath << std::endl;
    }
}


