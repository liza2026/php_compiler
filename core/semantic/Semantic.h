#ifndef PHP_COMPILER_SEMANTIC_H
#define PHP_COMPILER_SEMANTIC_H

#include <string>
#include <vector>
#include "core/nodes/DeclNode.h"
#include <map>
#include "core/semantic/ClassInfo.h"

/* Семантический анализ: обход дерева после парсера */
class Semantic {
public:
    bool run(std::vector<StmtNode*>* program);   // true - ошибок нет
    int errorCount() const { return errors; }

private:
    int errors = 0;
    int loops = 0;
    ClassNode* currentClass = nullptr;   // nullptr - позиция вне класса
    bool hasThis = false;                // есть ли объект
    std::map<std::string, FunctionNode*> functions;   // ключ - имя в нижнем регистре
    std::map<std::string, ClassInfo> classes;
    LocalTable mainLocals;               // переменные кода вне функций
    LocalTable* locals = nullptr;        // таблица того тела, которое сейчас обходим

    void collect(const std::vector<StmtNode*>& program);
    void collectMembers(ClassInfo& info);

    void addMember(std::map<std::string, MemberInfo>& table, const std::string& name,
               const MemberInfo& member, const std::string& what);

    void stmt(StmtNode* s);
    void expr(ExprNode* e);
    void func(FunctionNode* f, bool isCtor = false);
    void cls(ClassNode* c);

    void stmtList(const std::vector<StmtNode*>& list);
    void exprList(const std::vector<ExprNode*>& list);

    void error(int line, const std::string& msg);

    void checkTarget(ExprNode* target);
    void rewriteAssign(ExprNode* e);
    void checkList(ExprNode* list);
    void checkJump(StmtNode* s);
    void checkModifiers(int mods, int line);
    void checkInheritance();
    
    const ClassInfo* parentOf(const ClassInfo& info) const;
    void checkOverrides();
    void checkOverride(int mods, int parentMods, int line, const std::string& what);
    void buildConstants();
};

#endif //PHP_COMPILER_SEMANTIC_H