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
    virtual void apply(std::string source, std::string file) override {
        std::cout << "success! moving " + source + "/" + file + " to " + destination + "/" + file + "\n";
        std::filesystem::rename(source + "/" + file, destination + "/" + file);
    }
    virtual void serialise(std::ofstream& output) override {}
};


class regex_rule : public directory::rule {
private:
    std::regex regex;
    std::string destination;
public:
    regex_rule(std::string regex, std::string destination) : regex(regex), destination(destination) {}
    virtual bool check(std::string file) override {
        return std::regex_search(file, regex);
    }
    virtual void apply(std::string source, std::string file) override {
        std::cout << "success! moving " + source + "/" + file + " to " + destination + "/" + file + "\n";
        std::filesystem::rename(source + "/" + file, destination + "/" + file);
    }
    virtual void serialise(std::ofstream& output) override {}
};

static inline directory::listener listener;

void listener_function(directory::listener* listener) {
    while (true) {
        listener->update();
    }
}
static std::thread listener_thread(listener_function, &listener); //defines the thread as global

//to customize & dispatch on button click in different thread
void listener_start(directory::listener* listener) {
    listener->add_action("./move_from", false);
    listener->actions.at("./move_from").add_rule("move any .file", new regex_rule("\\.file", "./move_to"));
    listener->actions.at("./move_from").add_rule("move documents", new filetype_rule(document_types, "./move_to/documents"));
}

//keep around since know this one should always work, and if listener_start ever breaks deafult to test.
void listener_test() {
    listener.add_action("./move_from", false);
    listener.actions.at("./move_from").add_rule("move any .file", new regex_rule("\\.file", "./move_to"));
    listener.actions.at("./move_from").add_rule("move documents", new filetype_rule(document_types, "./move_to/documents"));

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
    std::cout << ui->comboBox->currentText().toStdString()
        + ", " + ui->comboBox_2->currentText().toStdString()
        + ", " + ui->comboBox_3->currentText().toStdString() << std::endl;

    listener_test();
}

void MainWindow::on_textEdit_textChanged()
{

}

