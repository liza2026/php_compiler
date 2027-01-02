#ifndef PHP_COMPILER_CLASSINFO_H
#define PHP_COMPILER_CLASSINFO_H

#include <map>
#include <string>
#include "core/nodes/DeclNode.h"
#include "core/semantic/ConstantPool.h"

/* свойство или константа */
struct MemberInfo {
    int modifiers;
    int line;
    ExprNode* value;        // начальное значение или nullptr
};

/* всё, что известно о классе */
struct ClassInfo {
    ClassNode* node = nullptr;
    std::map<std::string, MemberInfo> fields;
    std::map<std::string, MemberInfo> constants;
    std::map<std::string, FunctionNode*> methods;    // ключ в нижнем регистре
    ConstantPool pool;      // таблица констант класса
};

#endif //PHP_COMPILER_CLASSINFO_H