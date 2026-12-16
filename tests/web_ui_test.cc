#include <cassert>
#include <iostream>
#include <string>
#include "../src/WebUi.h"
int main() {
    std::string html = webui::indexHtml();
    assert(html.find("<!DOCTYPE html>") != std::string::npos);
    assert(html.find("/notes") != std::string::npos);
    assert(html.find("<form") != std::string::npos);
    assert(html.find("fetch") != std::string::npos);
    std::cout << "web_ui_test passed\n";
    return 0;
}
