#pragma once
#include <QString>

// The words of the side bar and the menu, in Chinese or in English. They stand in the program in Chinese; Words.cpp has the English ones.
namespace Words {
bool english();
void useEnglish(bool on);
bool systemIsChinese();             // Windows' own language
QString of(const char* chinese);    // as it is, or in English
QString of(const QString& chinese); // the same for one that was kept
}
