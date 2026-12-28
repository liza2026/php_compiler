#ifndef PHP_COMPILER_SEMANTIC_H
#define PHP_COMPILER_SEMANTIC_H

#include <string>
#include <vector>
#include "core/nodes/DeclNode.h"
#include <map>

/* Семантический анализ: обход дерева после парсера */
class Semantic {
public:
    bool run(std::vector<StmtNode*>* program);   // true - ошибок нет
    int errorCount() const { return errors; }

private:
    int errors = 0;
    int loops = 0;
    std::map<std::string, FunctionNode*> functions;   // ключ - имя в нижнем регистре
    std::map<std::string, ClassNode*> classes;

    void collect(const std::vector<StmtNode*>& program);

    void stmt(StmtNode* s);
    void expr(ExprNode* e);
    void func(FunctionNode* f, bool isCtor = false);
    void cls(ClassNode* c);

    void stmtList(const std::vector<StmtNode*>& list);
    void exprList(const std::vector<ExprNode*>& list);

    void error(int line, const std::string& msg);

    void checkTarget(ExprNode* target);
    void checkList(ExprNode* list);
    void checkJump(StmtNode* s);
    void checkModifiers(int mods, int line);
};

#endif //PHP_COMPILER_SEMANTIC_H