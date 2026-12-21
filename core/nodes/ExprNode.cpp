#include "ExprNode.h"

extern int yylineno;

ExprNode::ExprNode(ExprType type) : type(type), line(yylineno) {}

ExprNode* ExprNode::createInt(long long value) {
    ExprNode* result = new ExprNode(IntExpr);
    result->intValue = value;
    return result;
}

ExprNode* ExprNode::createFloat(double value) {
    ExprNode* result = new ExprNode(FloatExpr);
    result->floatValue = value;
    return result;
}

ExprNode* ExprNode::createBool(bool value) {
    ExprNode* result = new ExprNode(BoolExpr);
    result->boolValue = value;
    return result;
}

ExprNode* ExprNode::createString(std::string* value) {
    return createName(StringExpr, value);
}

ExprNode* ExprNode::createName(ExprType type, std::string* name) {
    ExprNode* result = new ExprNode(type);
    result->name = *name;
    return result;
}

ExprNode* ExprNode::createVar(std::string* name, bool byRef) {
    ExprNode* var = createName(VarExpr, name);
    return byRef ? createOp(RefExpr, var) : var;
}

ExprNode* ExprNode::createSimple(ExprType type) {
    return new ExprNode(type);
}

ExprNode* ExprNode::createOp(ExprType type, ExprNode* left, ExprNode* right) {
    ExprNode* result = new ExprNode(type);
    result->operands.push_back(left);
    if (right) result->operands.push_back(right);
    return result;
}

/* Слева от = и в foreach массив - это образец: его элементы места для записи.
   Вложенные [..] и ключи вида k => [..] тоже становятся образцами */
static void markPattern(ExprNode* list) {
    list->type = ListExpr;
    for (ExprNode* item : list->operands) {
        if (item && item->type == ArrayPairExpr) item = item->operands[1];
        if (item && item->type == ArrayExpr) markPattern(item);
    }
}

/* Узлы-операторы, для которых присваивание относится к самому правому операнду:
   !$x = f() это !($x = f()), $a && $b = 1 это $a && ($b = 1).
   Бинарные операторы в enum идут подряд: от PlusExpr до InstanceofExpr */
static bool isOperator(ExprType type) {
    switch (type) {
        case NotExpr: case UMinusExpr: case UPlusExpr: case BitNotExpr: case SilenceExpr:
        case TernaryExpr:
            return true;
        default:
            return type >= PlusExpr && type <= InstanceofExpr;
    }
}

/* Все присваивания: = += -= и т.д. $a[i] = v и $a[] = v сворачиваются в один узел */
ExprNode* ExprNode::createAssign(ExprType type, ExprNode* left, ExprNode* value) {
    if (left->parenthesized) return createOp(type, left, value);   // слева скобки: это ошибка, её найдёт семантика

    if (isOperator(left->type)) {
        ExprNode*& right = left->operands.back();
        right = createAssign(type, right, value);
        return left;
    }

    /* запись в элемент, свойство или статическое свойство - отдельные узлы.
       Остальное (в том числе ?->, A::CONST и составные присваивания) остаётся как есть */
    if (type != AssignExpr) return createOp(type, left, value);
    /* $a = &$b: присваивание по ссылке - отдельная операция */
    if (value->type == RefExpr && !value->parenthesized) {
        ExprNode* source = value->operands[0];
        delete value;
        return createOp(AssignRefExpr, left, source);
    }

    /* [$a, $b] = ... */
    if (left->type == ArrayExpr) {
        markPattern(left);
        return createOp(ListAssignExpr, left, value);
    }
    ExprType setType;
    switch (left->type) {
        case IndexExpr: setType = left->operands.size() == 2 ? ArraySetExpr : ArrayAppendExpr; break;
        case PropExpr: setType = PropSetExpr; break;
        case StaticMemberExpr:
            if (left->operands[1]->type == NameExpr) return createOp(type, left, value);   // A::CONST = 1
            setType = StaticPropSetExpr;
            break;
        default: return createOp(type, left, value);
    }
    left->type = setType;          // операнды левой части остаются на месте, добавляется значение
    left->operands.push_back(value);
    return left;
}

ExprNode* ExprNode::createTernary(ExprNode* cond, ExprNode* ifTrue, ExprNode* ifFalse) {
    ExprNode* result = new ExprNode(TernaryExpr);
    result->operands = {cond, ifTrue, ifFalse};
    return result;
}

ExprNode* ExprNode::createNamedArg(std::string* name, ExprNode* value) {
    ExprNode* result = createOp(NamedArgExpr, value);
    result->name = *name;
    return result;
}

ExprNode* ExprNode::createArray(std::vector<ExprNode*>* items) {
    ExprNode* result = new ExprNode(ArrayExpr);
    result->operands = *items;
    /* запятая в конце списка - не пропуск */
    if (!result->operands.empty() && !result->operands.back()) result->operands.pop_back();
    return result;
}

ExprNode* ExprNode::createPattern(std::vector<ExprNode*>* items) {
    ExprNode* result = createArray(items);
    markPattern(result);
    return result;
}

/* $o->m(), $o?->m(), A::m() - вызовы методов, а не вызовы значения свойства.
   ($o->p)() в скобках остаётся обычным вызовом */
static ExprType methodCallType(const ExprNode* callee) {
    if (callee->parenthesized) return CallExpr;
    switch (callee->type) {
        case PropExpr: return MethodCallExpr;
        case NullsafePropExpr: return NullsafeMethodCallExpr;
        case StaticMemberExpr: return StaticCallExpr;
        default: return CallExpr;
    }
}

/* По приоритетам new сворачивается раньше скобок: new Foo(1) разбирается как (new Foo)(1).
   Поэтому аргументы, идущие сразу после new, переносим в узел new */
ExprNode* ExprNode::createCall(ExprNode* callee, std::vector<ExprNode*>* args) {
    ExprNode* result = callee;
    ExprType kind = methodCallType(callee);
    if (callee->type == NewExpr && !callee->hasArgs && !callee->parenthesized) {
        /* аргументы конструктора */
    } else if (kind != CallExpr) {
        callee->type = kind;       // операнды уже [объект или класс, имя]
    } else {
        result = new ExprNode(CallExpr);
        result->operands.push_back(callee);
    }
    result->hasArgs = true;
    if (args) result->operands.insert(result->operands.end(), args->begin(), args->end());
    return result;
}

std::string exprTypeName(ExprType type) {
    switch (type) {
        case IntExpr: return "int";
        case FloatExpr: return "float";
        case StringExpr: return "string";
        case BoolExpr: return "bool";
        case NullExpr: return "null";
        case ConstExpr: return "name";
        case NameExpr: return "member name";
        case SelfExpr: return "self";
        case ParentExpr: return "parent";
        case StaticExpr: return "static";
        case VarExpr: return "$";
        case VarVarExpr: return "$ (variable variable)";
        case ArrayExpr: return "array [ ]";
        case ArrayPairExpr: return "=>";
        case SpreadExpr: return "...";
        case IndexExpr: return "[ ]";
        case PropSetExpr: return "->=";
        case StaticPropSetExpr: return "::=";
        case MethodCallExpr: return "->( )";
        case NullsafeMethodCallExpr: return "?->( )";
        case StaticCallExpr: return "::( )";
        case PropExpr: return "->";
        case NullsafePropExpr: return "?->";
        case StaticMemberExpr: return "::";
        case CallExpr: return "call ( )";
        case NamedArgExpr: return "named arg";
        case NewExpr: return "new";
        case RefExpr: return "& (reference)";
        case UMinusExpr: return "- (unary)";
        case UPlusExpr: return "+ (unary)";
        case NotExpr: return "!";
        case BitNotExpr: return "~";
        case SilenceExpr: return "@";
        case PreIncExpr: return "++ (prefix)";
        case PreDecExpr: return "-- (prefix)";
        case PostIncExpr: return "++ (postfix)";
        case PostDecExpr: return "-- (postfix)";
        case ThrowExpr: return "throw";
        case AssignExpr: return "=";
        case PlusAssignExpr: return "+=";
        case MinusAssignExpr: return "-=";
        case MulAssignExpr: return "*=";
        case DivAssignExpr: return "/=";
        case ConcatAssignExpr: return ".=";
        case ModAssignExpr: return "%=";
        case PowAssignExpr: return "**=";
        case AndAssignExpr: return "&=";
        case OrAssignExpr: return "|=";
        case XorAssignExpr: return "^=";
        case SlAssignExpr: return "<<=";
        case SrAssignExpr: return ">>=";
        case CoalesceAssignExpr: return "?\?=";
        case PlusExpr: return "+";
        case MinusExpr: return "-";
        case MulExpr: return "*";
        case DivExpr: return "/";
        case ModExpr: return "%";
        case PowExpr: return "**";
        case ConcatExpr: return ".";
        case SlExpr: return "<<";
        case SrExpr: return ">>";
        case BitAndExpr: return "&";
        case BitOrExpr: return "|";
        case BitXorExpr: return "^";
        case LessExpr: return "<";
        case GreaterExpr: return ">";
        case LessEqualExpr: return "<=";
        case GreaterEqualExpr: return ">=";
        case EqualExpr: return "==";
        case NotEqualExpr: return "!=";
        case IdenticalExpr: return "===";
        case NotIdenticalExpr: return "!==";
        case SpaceshipExpr: return "<=>";
        case BoolAndExpr: return "&&";
        case BoolOrExpr: return "||";
        case LogicalAndExpr: return "and";
        case LogicalOrExpr: return "or";
        case LogicalXorExpr: return "xor";
        case CoalesceExpr: return "?\?";
        case InstanceofExpr: return "instanceof";
        case TernaryExpr: return "? :";
        case ListExpr: return "list [ ]";
        case ListAssignExpr: return "[ ] = (list)";
        case AssignRefExpr: return "=&";
        case ArraySetExpr: return "[ ]=";
        case ArrayAppendExpr: return "[ ]= (append)";
    }
    return "?";
}
