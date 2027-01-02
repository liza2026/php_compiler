#include <algorithm>
#include "Semantic.h"
#include "core/helpers/Console.h"
#include <cctype>
#include <set>

static bool isCall(const ExprNode* e) {
    return e->type == CallExpr || e->type == MethodCallExpr ||
           e->type == NullsafeMethodCallExpr || e->type == StaticCallExpr;
}

/* можно ли записать значение в это выражение */
static bool isWritable(const ExprNode* e) {
    switch (e->type) {
        case (VarExpr): // $a
            return true;
        case (VarVarExpr):  // $$a
            return true;
        case (PropExpr):    // $o->x
            return true;
        case (NullsafePropExpr):    // $o?->x
            return false;
        case (IndexExpr):   // x[...]
            return isWritable(e->operands[0]) || isCall(e->operands[0]);
        case (StaticMemberExpr):    // A::$s / A::X
            return isWritable(e->operands[1]);
        default: return false;
    }
}

/* можно ли вычислить выражение без выполнения программы;*/
static bool isConstant(const ExprNode* e, bool allowNew) {
    if (!e) return true;

    switch (e->type) {
        /* листья*/
        case IntExpr: case FloatExpr: case StringExpr: case BoolExpr: case NullExpr:
        case ConstExpr: case NameExpr: case SelfExpr: case ParentExpr:
            return true;

        /* сначала своё условие, потом дети */
        case StaticMemberExpr:      // A::X
            if (e->operands[0]->type == StaticExpr) return false;   // static::X
            if (e->operands[1]->type != NameExpr) return false;     // A::$s
            break;

        case NewExpr:               // new Foo(...)
            if (!allowNew) return false;
            if (e->operands[0]->type == StaticExpr || e->operands[0]->type == VarExpr) return false;
            break;

        /* сами по себе разрешены, всё решают дети */
        case ArrayExpr: case ArrayPairExpr: case SpreadExpr: case IndexExpr: case NamedArgExpr:
        case UMinusExpr: case UPlusExpr: case NotExpr: case BitNotExpr: case TernaryExpr:
            break;

        /* бинарные операции можно, всё остальное нельзя */
        default:
            if (e->type >= PlusExpr && e->type <= CoalesceExpr) break;
            return false;
    }

    /* проверяем детей */
    for (const ExprNode* child : e->operands) {
        if (!isConstant(child, allowNew)) return false;
    }
    return true;
}

static std::string lower(const std::string& s) {
    std::string result = s;
    for (char& c : result) {
        c = std::tolower(static_cast<unsigned char>(c));
    }
    return result;
}

/* классы, которые есть в PHP без объявления */
static bool isBuiltinClass(const std::string& key) {
    return key == "exception";
}

static void dumpLocals(const std::string& where, const LocalTable& table) {
    for (const auto& [name, slot] : table.slots) {
        Console::Log("[LOCALS " + where + "] $" + name + " -> слот " + std::to_string(slot));
    }
}

bool Semantic::run(std::vector<StmtNode*>* program) {
    if (!program) return true;
    collect(*program);      // сначала таблицы, потом проверки
    int before = errors;
    checkInheritance();
    if (errors == before) checkOverrides();   // при цикле обход родителей не закончится
    mainLocals.count = 1;   // слот 0 занят параметром String[] args у main
    locals = &mainLocals;
    stmtList(*program);
    dumpLocals("main", mainLocals);
    if (errors == 0) buildConstants();
    return errors == 0;
}

void Semantic::collect(const std::vector<StmtNode *> &program) {
    for (StmtNode* s : program) {
        /* если это функция... */
        if (s->type == FunctionDeclStmt) {
            std::string key = lower(s->function->name);
            /* ...и в таблице нет её имени */
            if (!functions.count(key)) {
                functions[key] = s->function;
                Console::SemanticLog(s->line, "в таблицу функций: " + s->function->name);
            } else {    /* иначе ошибка */
                error(s->line, "функция " + s->function->name + " уже объявлена в строке " +
                               std::to_string(functions[key]->line));
            }
        }

        /* если это класс */
        if (s->type == ClassDeclStmt) {
            /* объявить класс со встроенным именем - ошибка */
            std::string key = lower(s->classDecl->name);
            if (isBuiltinClass(key)) {
                error(s->line, "класс " + s->classDecl->name + " уже объявлен в php");
            }
            /* и его имени нет в таблице */
            else if (!classes.count(key)) {
                classes[key].node = s->classDecl;
                Console::SemanticLog(s->line, "в таблицу классов: " + s->classDecl->name);
                collectMembers(classes[key]);
            } else {    /* иначе ошибка */
                error(s->line, "класс " + s->classDecl->name + " уже объявлен в строке " +
                               std::to_string(classes[key].node->line));
            }
        }
    }
}

/* если модификатор доступа не указан, то это public */
static int withAccess(int mods) {
    if (!(mods & (ModPublic | ModProtected | ModPrivate))) mods |= ModPublic;
    return mods;
}

void Semantic::addMember(std::map<std::string, MemberInfo>& table, const std::string& name,
                         const MemberInfo& member, const std::string& what) {
    if (table.count(name)) {
        error(member.line, what + " " + name + " уже есть в классе, первое объявление в строке " +
                           std::to_string(table[name].line));
        return;
    }
    table[name] = member;
    Console::SemanticLog(member.line, "в таблицу класса добавлено: " + what + " " + name);
}

void Semantic::collectMembers(ClassInfo& info) {
    for (ClassMemberNode* m : info.node->members) {
        if (m->type == MethodMember) {
            FunctionNode* method = m->method;
            method->modifiers = withAccess(method->modifiers);

            std::string key = lower(method->name);
            if (info.methods.count(key)) {
                error(method->line, "метод " + method->name + " уже есть в классе, первое объявление в строке " +
                                    std::to_string(info.methods[key]->line));
            } else {
                info.methods[key] = method;
                Console::SemanticLog(method->line, "в таблицу класса добавлено: метод " + method->name);
            }

            /* параметры конструктора с модификатором - это свойства */
            if (key == "__construct") {
                for (ParamNode* p : method->params) {
                    if (p->modifiers) {
                        addMember(info.fields, p->name,
                                  {withAccess(p->modifiers), p->line, p->defaultValue}, "свойство");
                    }
                }
            }
        } else {
            m->modifiers = withAccess(m->modifiers);
            bool isConst = m->type == ConstMember;
            for (VarDeclNode* v : m->vars) {
                /* строку берём у члена класса: value может быть nullptr */
                addMember(isConst ? info.constants : info.fields, v->name,
                          {m->modifiers, m->line, v->value}, isConst ? "константа" : "свойство");
            }
        }
    }
}

void Semantic::checkInheritance() {
    for (const auto& [name, info] : classes) {
        ClassNode* node = info.node;
        if (node->parent.empty()) continue;

        std::string p = lower(node->parent);          // ключи в таблице - в нижнем регистре
        if (!classes.count(p) && !isBuiltinClass(p)) {
            error(node->line, "класс " + node->name + " наследует необъявленный класс " + node->parent);
            continue;
        }

        std::set<std::string> visited;                   // где уже были
        std::string chain = node->name;               // цепочка для сообщения
        std::string parentName = node->parent;        // имя, как написано в программе

        /* идти вверх, пока родитель есть в таблице и мы в нём ещё не были */
        while (classes.count(p) && visited.insert(p).second) {
            chain += " -> " + parentName;
            if (p == name) {
                error(node->line, "циклическое наследование: " + chain);
                break;
            }
            parentName = classes.at(p).node->parent;  // пусто, если extends нет
            p = lower(parentName);
        }
    }
}

/* родитель из таблицы; nullptr, если его нет или он встроенный */
const ClassInfo* Semantic::parentOf(const ClassInfo& info) const {
    auto found = classes.find(lower(info.node->parent));
    return found == classes.end() ? nullptr : &found->second;
}

void Semantic::checkOverrides() {
    for (const auto& [className, info] : classes) {
        const std::string prefix = info.node->name + "::";

        /* свойства */
        for (const auto& [name, field] : info.fields) {
            for (const ClassInfo* p = parentOf(info); p; p = parentOf(*p)) {
                auto found = p->fields.find(name);
                if (found != p->fields.end()) {
                    checkOverride(field.modifiers, found->second.modifiers, field.line,
                                  "свойство " + prefix + "$" + name);
                    break;          // нужен только ближайший предок
                }
            }
        }

        /* константы */
        for (const auto& [name, constant] : info.constants) {
            for (const ClassInfo* p = parentOf(info); p; p = parentOf(*p)) {
                auto found = p->constants.find(name);
                if (found != p->constants.end()) {
                    checkOverride(constant.modifiers, found->second.modifiers, constant.line,
                                  "константа " + prefix + name);
                    break;
                }
            }
        }

        /* методы */
        for (const auto& [name, method] : info.methods) {
            if (name == "__construct") continue;     // конструктору можно сужать доступ
            for (const ClassInfo* p = parentOf(info); p; p = parentOf(*p)) {
                auto found = p->methods.find(name);
                if (found != p->methods.end()) {
                    checkOverride(method->modifiers, found->second->modifiers, method->line,
                                  "метод " + prefix + method->name + "()");
                    break;
                }
            }
        }
    }
}

void Semantic::checkOverride(int mods, int parentMods, int line, const std::string& what) {
    if (parentMods & ModPrivate) return;             // private не наследуется

    const int access = ModPublic | ModProtected | ModPrivate;
    /* public = 1, protected = 2, private = 4: больше число - строже доступ */
    if ((mods & access) > (parentMods & access))
        error(line, what + ": доступ не может быть строже, чем у родителя");

    if ((mods & ModStatic) != (parentMods & ModStatic))
        error(line, what + ": static должен совпадать с родительским");
}

void Semantic::buildConstants() {
    for (auto& [key, info] : classes) {
        /* класс без extends наследуется от Value из пакета rtl */
        std::string parentName = "rtl/Value";
        if (const ClassInfo* parent = parentOf(info)) {
            parentName = parent->node->name;     // имя, как в объявлении родителя
        } else if (!info.node->parent.empty()) {
            parentName = "rtl/Exception";        // встроенный класс
        }

        info.pool.classRef(info.node->name);
        info.pool.classRef(parentName);
        info.pool.dump(info.node->name);
    }
}

void Semantic::stmt(StmtNode* s) {
    if (!s) return;
    Console::SemanticLog(s->line, "stmt: " + stmtTypeName(s->type));

    /* вход в цикл */
    bool isLoop = s->type == WhileStmt || s->type == DoWhileStmt || s->type == ForStmt ||
              s->type == ForeachStmt || s->type == SwitchStmt;
    if (isLoop) loops++;

    /* try без catch и finally - нужен хотя бы один из них */
    if (s->type == TryStmt && s->catches.empty() && !s->finallyBody) {
        error(s->line, "try без catch и finally");
    }

    /* переменная в catch - тоже локальная */
    if (s->type == CatchStmt && !s->catchVar.empty()) {
        s->catchSlot = locals->add(s->catchVar);
    }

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
    if (s->type == BreakStmt || s->type == ContinueStmt) checkJump(s);

    /* выход из цикла после обработки тела */
    if (isLoop) loops--;
}

void Semantic::expr(ExprNode* e) {
    if (!e) return;
    Console::SemanticLog(e->line, "expr: " + exprTypeName(e->type));

    /* эти типы идут в enum подряд */
    bool isAssign = e->type >= AssignExpr && e->type <= CoalesceAssignExpr;
    bool isIncDec = e->type >= PreIncExpr && e->type <= PostDecExpr;

    if (isAssign || isIncDec) checkTarget(e->operands[0]);
    if (e->type == ListAssignExpr) checkList(e->operands[0]);
    if (e->type == AssignRefExpr) {
        checkTarget(e->operands[0]);
        ExprNode* source = e->operands[1];
        if (!isCall(source) && !isWritable(source))
            error(e->line, "справа от =& должна быть переменная или вызов");
    }
    if (e->type == ArrayExpr) {
        for (ExprNode* item : e->operands) {
            if (!item) {
                error(e->line, "пустой элемент в массиве");
                break;
            }
        }
    }

    if (e->type == VarExpr && e->name == "this") {
        if (!currentClass) {
            error(e->line, "$this нельзя использовать вне класса");
        }
        else if (!hasThis) {
            error(e->line, "$this недоступен: здесь нет объекта");
        }
    }

    if (e->type == SelfExpr || e->type == StaticExpr) {
        if (!currentClass) {
            error(e->line, exprTypeName(e->type) + " нельзя использовать вне класса");
        }
    }

    if (e->type == ParentExpr) {
        if (!currentClass) {
            error(e->line, exprTypeName(e->type) + " нельзя использовать вне класса");
        }
        else if (currentClass->parent.empty()) {
            error(e->line, "parent нельзя использовать: у класса " + currentClass->name + " нет родителя");
        }
    }

    /* $this уже в таблице, если объект есть; если нет - это ошибка выше */
    if (e->type == VarExpr && locals && (e->name != "this" || hasThis)) {
        e->slot = locals->add(e->name);
        Console::SemanticLog(e->line, "переменная $" + e->name + " -> слот " + std::to_string(e->slot));
    }

    /* в A::$x часть $x - это имя свойства, а не локальная переменная */
    if (e->type == StaticMemberExpr && e->operands[1]->type == VarExpr) {
        expr(e->operands[0]);
    } else {
        exprList(e->operands);
    }
    rewriteAssign(e);    // после проверок и обхода детей
}

void Semantic::func(FunctionNode* f, bool isCtor) {
    if (!f) return;
    Console::SemanticLog(f->line, "function: " + f->name);

    bool hasDefaultValue = false;
    bool hasVariadic = false;
    std::vector<std::string> names;
    /* у каждой функции своя таблица; внешнюю запоминаем */
    LocalTable* outer = locals;
    locals = &f->locals;
    if (hasThis) locals->add("this");       // слот 0 - объект

    for (ParamNode* p : f->params) {
        locals->add(p->name);

        /* ... не у последнего параметра */
        if (p->variadic && !hasVariadic) {
            hasVariadic = true;
        } else if (hasVariadic) {
            error(p->line, "параметр $" + p->name + " стоит после параметра с ..., а тот должен быть последним");
        }

        /* обязательный после параметра со значением по умолчанию */
        if (p->defaultValue && !hasDefaultValue) {
            hasDefaultValue = true;
        } else if (hasDefaultValue && !p->defaultValue && !p->variadic) {
            error(p->line, "обязательный параметр $" + p->name + " стоит после необязательного");
        }

        /* повторное имя */
        if (std::find(names.begin(), names.end(), p->name) == names.end()) {
            names.push_back(p->name);
        } else {
            error(p->line, "параметр $" + p->name + " объявлен повторно");
        }

        /* параметр $this */
        if (p->name == "this") {
            error(p->line, "$this нельзя использовать как имя параметра");
        }

        /* параметр с модификатором объявляет свойство класса */
        if (p->modifiers) {
            checkModifiers(p->modifiers, p->line);
            if (!isCtor)
                error(p->line, "модификатор у параметра $" + p->name + " разрешён только в конструкторе");
            if (p->modifiers & ModStatic)
                error(p->line, "параметр $" + p->name + " не может быть static");
            if (p->variadic)
                error(p->line, "параметр с ... ($" + p->name + ") не может объявлять свойство");
        }

        expr(p->defaultValue);
        if (!isConstant(p->defaultValue, true)) {
            error(p->line, "значение по умолчанию у $" + p->name + " не является константным выражением");
        }
    }
    stmt(f->body);
    dumpLocals(f->name, f->locals);
    locals = outer;
}

void Semantic::cls(ClassNode* c) {
    if (!c) return;
    currentClass = c;
    LocalTable* outer = locals;
    locals = nullptr;       // значения свойств и констант - не код функции
    Console::SemanticLog(c->line, "class: " + c->name);

    if (c->modifiers) {
        error(c->line, "у класса " + c->name + " не может быть модификаторов");
    }

    for (ClassMemberNode* m : c->members) {
        if (m->type == MethodMember) {
            /* у метода данные лежат в m->method */
            FunctionNode* method = m->method;
            checkModifiers(method->modifiers, method->line);
            if (!method->body) {
                error(method->line, "у метода " + method->name + " нет тела");
            }
            hasThis = !(method->modifiers & ModStatic);
            func(method, lower(method->name) == "__construct");
            hasThis = false;
        } else {
            /* свойство или константа: m->method здесь nullptr */
            checkModifiers(m->modifiers, m->line);
            if (m->type == ConstMember && (m->modifiers & ModStatic)) {
                error(m->line, "константа класса не может быть static");
            }
            for (VarDeclNode* v : m->vars) {
                expr(v->value);
                if (!isConstant(v->value, false)) {
                    error(m->line, "значение " + v->name + " не является константным выражением");
                }
            }
        }
    }
    currentClass = nullptr;
    locals = outer;
}

void Semantic::checkTarget(ExprNode* target) {
    if (target->parenthesized)
        error(target->line, "нельзя присваивать в выражение в скобках");
    else if (target->type == VarExpr && target->name == "this")
        error(target->line, "нельзя присваивать в $this");
    else if (!isWritable(target))
        error(target->line, "нельзя записать значение в \"" + exprTypeName(target->type) + "\"");
}

void Semantic::rewriteAssign(ExprNode* e) {
    if (e->type != AssignExpr) return;

    ExprNode* target = e->operands[0];
    if (target->parenthesized) return;      // ошибку уже выдал checkTarget
    ExprNode* value = e->operands[1];

    if (target->type == IndexExpr) {                // a[i] = v
        ExprNode* array = target->operands[0];
        /* у $a[] индекса нет */
        ExprNode* index = target->operands.size() > 1 ? target->operands[1] : nullptr;
        e->type = IndexAssignExpr;
        e->operands = {array, index, value};
    }
    else if (target->type == PropExpr) {            // o->name = v
        ExprNode* object = target->operands[0];
        ExprNode* name = target->operands[1];
        e->type = PropAssignExpr;
        e->operands = {object, name, value};
    }
    else if (target->type == StaticMemberExpr) {    // A::$name = v
        ExprNode* classExpr = target->operands[0];
        ExprNode* name = target->operands[1];
        e->type = StaticAssignExpr;
        e->operands = {classExpr, name, value};
    }
    else {
        return;                                     // $a = v остаётся как есть
    }

    delete target;                                  // дети уже переехали в e
    Console::SemanticLog(e->line, "преобразование в " + exprTypeName(e->type));
}

void Semantic::checkList(ExprNode* list) {
    bool empty = true;
    for (ExprNode* item : list->operands) {
        if (!item) continue;                                         // пропуск: [, $b]
        empty = false;
        if (item->type == ArrayPairExpr) item = item->operands[1];   // 'k' => $v
        if (item->type == RefExpr) item = item->operands[0];         // &$v
        if (item->type == ListExpr) checkList(item);                 // [[$a], $b]
        else checkTarget(item);
    }
    if (empty) error(list->line, "пустой список слева от =");
}

void Semantic::checkJump(StmtNode* s) {
    ExprNode* level = s->expr;                      // nullptr, если числа нет
    std::string name = stmtTypeName(s->type);       // "break" или "continue"

    if (level && (level->type != IntExpr || level->intValue <= 0)) {
        error(s->line, name + ": уровень должен быть целым положительным числом");
    } else if (loops == 0) {
        error(s->line, name + " вне цикла");
    } else if (level && loops < level->intValue) {
        error(s->line, name + ": нет столько вложенных циклов");
    }
}

void Semantic::checkModifiers(int mods, int line) {
    /* считаем, сколько битов доступа установлено */
    int access = 0;
    if (mods & ModPublic) access++;
    if (mods & ModProtected) access++;
    if (mods & ModPrivate) access++;

    if (access > 1) {
        error(line, "указано несколько модификаторов доступа");
    }
    else if (mods & ModRepeated) {
        error(line, "модификатор указан дважды");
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