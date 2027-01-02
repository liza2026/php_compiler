#include "ConstantPool.h"
#include "core/helpers/Console.h"
#include <cstring>

ConstantPool::ConstantPool() {
    items.push_back(Constant());        // нулевого номера в JVM нет
}

int ConstantPool::add(const std::string& key, const Constant& constant) {
    auto found = index.find(key);
    if (found != index.end()) return found->second;

    int number = static_cast<int>(items.size());
    items.push_back(constant);
    index[key] = number;

    /* Long и Double занимают два номера */
    if (constant.tag == CONST_LONG || constant.tag == CONST_DOUBLE) {
        items.push_back(Constant());
    }
    return number;
}

int ConstantPool::utf8(const std::string& text) {
    Constant c;
    c.tag = CONST_UTF8;
    c.text = text;
    return add("utf8:" + text, c);
}

int ConstantPool::longValue(long long value) {
    Constant c;
    c.tag = CONST_LONG;
    c.longValue = value;
    return add("long:" + std::to_string(value), c);
}

int ConstantPool::doubleValue(double value) {
    Constant c;
    c.tag = CONST_DOUBLE;
    c.doubleValue = value;

    /* ключ по битам: std::to_string округляет до 6 знаков */
    unsigned long long bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return add("double:" + std::to_string(bits), c);
}

int ConstantPool::string(const std::string& text) {
    Constant c;
    c.tag = CONST_STRING;
    c.first = utf8(text);
    return add("string:" + std::to_string(c.first), c);
}

int ConstantPool::classRef(const std::string& name) {
    Constant c;
    c.tag = CONST_CLASS;
    c.first = utf8(name);
    return add("class:" + std::to_string(c.first), c);
}

int ConstantPool::nameAndType(const std::string& name, const std::string& descriptor) {
    Constant c;
    c.tag = CONST_NAMEANDTYPE;
    c.first = utf8(name);
    c.second = utf8(descriptor);
    return add("nat:" + std::to_string(c.first) + ":" + std::to_string(c.second), c);
}

void ConstantPool::dump(const std::string& title) const {
    for (size_t i = 1; i < items.size(); i++) {
        const Constant& c = items[i];
        std::string refs = "#" + std::to_string(c.first) + " #" + std::to_string(c.second);
        std::string line;
        switch (c.tag) {
            case CONST_UTF8:        line = "Utf8 " + c.text; break;
            case CONST_LONG:        line = "Long " + std::to_string(c.longValue); break;
            case CONST_DOUBLE:      line = "Double " + std::to_string(c.doubleValue); break;
            case CONST_CLASS:       line = "Class #" + std::to_string(c.first); break;
            case CONST_STRING:      line = "String #" + std::to_string(c.first); break;
            case CONST_FIELDREF:    line = "Fieldref " + refs; break;
            case CONST_METHODREF:   line = "Methodref " + refs; break;
            case CONST_NAMEANDTYPE: line = "NameAndType " + refs; break;
            case CONST_EMPTY:       continue;
        }
        Console::Log("[CONST " + title + "] #" + std::to_string(i) + " = " + line);
    }
}