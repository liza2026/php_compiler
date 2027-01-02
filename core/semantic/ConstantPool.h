#ifndef PHP_COMPILER_CONSTANTPOOL_H
#define PHP_COMPILER_CONSTANTPOOL_H

#include <map>
#include <string>
#include <vector>

/* номера типов констант из спецификации JVM */
enum ConstantTag {
    CONST_EMPTY       = 0,   // пустая ячейка
    CONST_UTF8        = 1,
    CONST_LONG        = 5,
    CONST_DOUBLE      = 6,
    CONST_CLASS       = 7,
    CONST_STRING      = 8,
    CONST_FIELDREF    = 9,
    CONST_METHODREF   = 10,
    CONST_NAMEANDTYPE = 12
};

struct Constant {
    ConstantTag tag = CONST_EMPTY;
    std::string text;           // для Utf8
    long long longValue = 0;    // для Long
    double doubleValue = 0;     // для Double
    int first = 0;              // ссылки на другие константы
    int second = 0;
};

/* Таблица констант одного класса.
   Каждый метод возвращает номер константы; повторно одна и та же не добавляется */
class ConstantPool {
public:
    ConstantPool();

    int utf8(const std::string& text);
    int longValue(long long value);
    int doubleValue(double value);
    int string(const std::string& text);
    int classRef(const std::string& name);
    int nameAndType(const std::string& name, const std::string& descriptor);
    int fieldRef(const std::string& owner, const std::string& name, const std::string& descriptor);
    int methodRef(const std::string& owner, const std::string& name, const std::string& descriptor);

    void dump(const std::string& title) const;

private:
    std::vector<Constant> items;        // номер константы = индекс в векторе
    std::map<std::string, int> index;   // описание константы -> её номер

    int add(const std::string& key, const Constant& constant);
};

#endif //PHP_COMPILER_CONSTANTPOOL_H