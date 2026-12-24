#include "Semantic.h"
#include "core/helpers/Console.h"

bool Semantic::run(std::vector<StmtNode*>* program) {
    if (!program) return true;
    stmtList(*program);
    return errors == 0;
}

void Semantic::stmt(StmtNode* s) {
    if (!s) return;
    Console::SemanticLog(s->line, "stmt: " + stmtTypeName(s->type));

    /* у каждого вида оператора заполнены только свои поля, пустые пропускаются */
    expr(s->expr);
    exprList(s->exprList);
    exprList(s->forInit);
    exprList(s->forCond);
    exprList(s->forStep);
    expr(s->foreachKey);
    expr(s->foreachValue);
    stmt(s->body);
    stmtList(s->stmts);
    stmtList(s->elseIfs);
    stmt(s->elseBody);
    stmtList(s->cases);
    stmtList(s->catches);
    stmt(s->finallyBody);
    func(s->function);
    cls(s->classDecl);
}

void Semantic::expr(ExprNode* e) {
    if (!e) return;
    Console::SemanticLog(e->line, "expr: " + exprTypeName(e->type));
    exprList(e->operands);
}

void Semantic::func(FunctionNode* f) {
    if (!f) return;
    Console::SemanticLog(f->line, "function: " + f->name);
    for (ParamNode* p : f->params) expr(p->defaultValue);
    stmt(f->body);
}

void Semantic::cls(ClassNode* c) {
    if (!c) return;
    Console::SemanticLog(c->line, "class: " + c->name);
    for (ClassMemberNode* m : c->members) {
        for (VarDeclNode* v : m->vars) expr(v->value);
        func(m->method);
    }
}

void Semantic::stmtList(const std::vector<StmtNode*>& list) {
    for (StmtNode* s : list) stmt(s);
}

void Semantic::exprList(const std::vector<ExprNode*>& list) {
    for (ExprNode* e : list) expr(e);
}

void Semantic::error(int line, const std::string& msg) {
    errors++;
    Console::SemanticError(line, msg);
}