#include <iostream>
#include <vector>
#include <string>
#include <map>
#include <memory>
#include <cctype>

enum TokenType {
    ID, NUMBER, PLUS, MINUS, LPAREN, RPAREN, COLON, SEMICOLON, DOT, QUESTION, END_OF_FILE, ERROR
};

struct Token {
    TokenType type;
    std::string str;
    int val;
};

class Lexer {
    std::string input;
    size_t pos = 0;
public:
    Lexer(std::string s) : input(s) {}
    
    Token next() {
        while (pos < input.size()) {
            if (isspace(input[pos])) {
                pos++;
            } else if (pos + 1 < input.size() && input[pos] == '/' && input[pos+1] == '/') {
                while (pos < input.size() && input[pos] != '\n') pos++;
            } else if (pos + 1 < input.size() && input[pos] == '/' && input[pos+1] == '*') {
                pos += 2;
                while (pos + 1 < input.size() && !(input[pos] == '*' && input[pos+1] == '/')) pos++;
                if (pos + 1 < input.size()) pos += 2;
            } else if (input[pos] == '#') {
                while (pos < input.size() && input[pos] != '\n') pos++;
            } else {
                break;
            }
        }
        if (pos >= input.size()) return {END_OF_FILE, "", 0};
        
        char c = input[pos];
        if (isalpha(c) || c == '_') {
            size_t start = pos;
            while (pos < input.size() && (isalnum(input[pos]) || input[pos] == '_')) pos++;
            return {ID, input.substr(start, pos - start), 0};
        }
        if (isdigit(c)) {
            size_t start = pos;
            if (c == '0' && pos + 1 < input.size() && (input[pos+1] == 'x' || input[pos+1] == 'X')) {
                pos += 2;
                while (pos < input.size() && isxdigit(input[pos])) pos++;
                return {NUMBER, input.substr(start, pos - start), (int)std::stoll(input.substr(start, pos - start), nullptr, 16)};
            }
            while (pos < input.size() && isdigit(input[pos])) pos++;
            return {NUMBER, input.substr(start, pos - start), (int)std::stoll(input.substr(start, pos - start))};
        }
        pos++;
        switch (c) {
            case '+': return {PLUS, "+", 0};
            case '-': return {MINUS, "-", 0};
            case '(': return {LPAREN, "(", 0};
            case ')': return {RPAREN, ")", 0};
            case ':': return {COLON, ":", 0};
            case ';': return {SEMICOLON, ";", 0};
            case '.': return {DOT, ".", 0};
            case '?': return {QUESTION, "?", 0};
            default: return {ERROR, std::string(1, c), 0};
        }
    }
};

std::map<std::string, int> global_labels;

struct Expr {
    virtual ~Expr() = default;
    virtual int eval(int current_item_addr) const = 0;
    virtual std::unique_ptr<Expr> clone() const = 0;
};

struct NumberExpr : Expr {
    int val;
    NumberExpr(int v) : val(v) {}
    int eval(int) const override { return val; }
    std::unique_ptr<Expr> clone() const override { return std::make_unique<NumberExpr>(val); }
};

struct QuestionExpr : Expr {
    int eval(int current_item_addr) const override { return current_item_addr + 1; }
    std::unique_ptr<Expr> clone() const override { return std::make_unique<QuestionExpr>(); }
};

struct IdExpr : Expr {
    std::string id;
    IdExpr(std::string i) : id(i) {}
    int eval(int) const override {
        if (global_labels.count(id)) return global_labels[id];
        std::cerr << "Undefined label: " << id << "\n";
        exit(1);
    }
    std::unique_ptr<Expr> clone() const override { return std::make_unique<IdExpr>(id); }
};

struct NegExpr : Expr {
    std::unique_ptr<Expr> expr;
    NegExpr(std::unique_ptr<Expr> e) : expr(std::move(e)) {}
    int eval(int c) const override { return -expr->eval(c); }
    std::unique_ptr<Expr> clone() const override { return std::make_unique<NegExpr>(expr->clone()); }
};

struct AddExpr : Expr {
    std::unique_ptr<Expr> left, right;
    AddExpr(std::unique_ptr<Expr> l, std::unique_ptr<Expr> r) : left(std::move(l)), right(std::move(r)) {}
    int eval(int c) const override { return left->eval(c) + right->eval(c); }
    std::unique_ptr<Expr> clone() const override { return std::make_unique<AddExpr>(left->clone(), right->clone()); }
};

struct SubExpr : Expr {
    std::unique_ptr<Expr> left, right;
    SubExpr(std::unique_ptr<Expr> l, std::unique_ptr<Expr> r) : left(std::move(l)), right(std::move(r)) {}
    int eval(int c) const override { return left->eval(c) - right->eval(c); }
    std::unique_ptr<Expr> clone() const override { return std::make_unique<SubExpr>(left->clone(), right->clone()); }
};

class Parser {
    Lexer lexer;
    std::vector<Token> tokens;
    size_t pos = 0;
    
public:
    Parser(std::string s) : lexer(s) {
        while (true) {
            Token t = lexer.next();
            tokens.push_back(t);
            if (t.type == END_OF_FILE) break;
        }
    }
    
    Token peek(int offset = 0) {
        if (pos + offset < tokens.size()) return tokens[pos + offset];
        return tokens.back();
    }
    
    Token get() {
        Token t = peek();
        if (pos < tokens.size() - 1) pos++;
        return t;
    }
    
    void consume(TokenType type) {
        if (peek().type == type) {
            get();
        } else {
            std::cerr << "Expected token type " << type << " but got " << peek().type << " (" << peek().str << ")\n";
            exit(1);
        }
    }
    
    bool match(TokenType type) {
        if (peek().type == type) {
            get();
            return true;
        }
        return false;
    }

    std::unique_ptr<Expr> parse_expression() {
        auto left = parse_term();
        while (peek().type == PLUS || peek().type == MINUS) {
            TokenType op = get().type;
            auto right = parse_term();
            if (op == PLUS) left = std::make_unique<AddExpr>(std::move(left), std::move(right));
            else left = std::make_unique<SubExpr>(std::move(left), std::move(right));
        }
        return left;
    }

    std::unique_ptr<Expr> parse_term() {
        if (match(MINUS)) {
            return std::make_unique<NegExpr>(parse_term());
        }
        if (match(PLUS)) {
            return parse_term();
        }
        if (match(LPAREN)) {
            auto expr = parse_expression();
            consume(RPAREN);
            return expr;
        }
        if (peek().type == NUMBER) {
            return std::make_unique<NumberExpr>(get().val);
        }
        if (match(QUESTION)) {
            return std::make_unique<QuestionExpr>();
        }
        if (peek().type == ID) {
            return std::make_unique<IdExpr>(get().str);
        }
        std::cerr << "Expected term, got " << peek().str << "\n";
        exit(1);
    }
};

struct Item {
    std::vector<std::string> labels;
    std::unique_ptr<Expr> expr;
    int address;
    int eval_address;
};

struct Instruction {
    std::vector<std::string> labels;
    std::string opcode;
    std::vector<Item> items;
    int address;
};

std::vector<Instruction> parse_program(Parser& parser) {
    std::vector<Instruction> instructions;
    int current_address = 0;
    
    while (parser.peek().type != END_OF_FILE) {
        Instruction inst;
        while (parser.peek().type == ID && parser.peek(1).type == COLON) {
            inst.labels.push_back(parser.get().str);
            parser.consume(COLON);
        }
        
        if (parser.peek().type == END_OF_FILE) {
            for (const auto& label : inst.labels) {
                global_labels[label] = current_address;
            }
            break;
        }
        
        if (parser.peek().type == SEMICOLON) {
            for (const auto& label : inst.labels) {
                global_labels[label] = current_address;
            }
            parser.consume(SEMICOLON);
            continue;
        }
        
        if (parser.peek().type == DOT) {
            inst.opcode = ".";
            parser.get();
        } else if (parser.peek().type == ID) {
            inst.opcode = parser.get().str;
        } else {
            std::cerr << "Expected opcode, got " << parser.peek().str << "\n";
            exit(1);
        }
        
        if (inst.opcode != ".") {
            inst.address = current_address;
            for (const auto& label : inst.labels) {
                global_labels[label] = current_address;
            }
            current_address++;
        } else {
            inst.address = current_address;
            for (const auto& label : inst.labels) {
                global_labels[label] = current_address;
            }
        }
        
        while (parser.peek().type != SEMICOLON && parser.peek().type != END_OF_FILE) {
            Item item;
            while (parser.peek().type == ID && parser.peek(1).type == COLON) {
                item.labels.push_back(parser.get().str);
                parser.consume(COLON);
            }
            item.address = current_address;
            item.eval_address = current_address;
            for (const auto& label : item.labels) {
                global_labels[label] = current_address;
            }
            item.expr = parser.parse_expression();
            current_address++;
            inst.items.push_back(std::move(item));
        }
        if (parser.peek().type == SEMICOLON) {
            parser.consume(SEMICOLON);
        }
        
        if (inst.opcode != ".") {
            if (inst.items.size() == 0) {
                for (int k = 0; k < 3; k++) {
                    Item item;
                    item.address = current_address++;
                    item.eval_address = item.address;
                    item.expr = std::make_unique<QuestionExpr>();
                    inst.items.push_back(std::move(item));
                }
            } else if (inst.items.size() == 1) {
                Item item2;
                item2.address = current_address++;
                item2.eval_address = inst.items[0].eval_address;
                item2.expr = inst.items[0].expr->clone();
                inst.items.push_back(std::move(item2));
                
                Item item3;
                item3.address = current_address++;
                item3.eval_address = item3.address;
                item3.expr = std::make_unique<QuestionExpr>();
                inst.items.push_back(std::move(item3));
            } else if (inst.items.size() == 2) {
                Item item3;
                item3.address = current_address++;
                item3.eval_address = item3.address;
                item3.expr = std::make_unique<QuestionExpr>();
                inst.items.push_back(std::move(item3));
            }
        }
        
        instructions.push_back(std::move(inst));
    }
    return instructions;
}

int main() {
    std::string input((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
    Parser parser(input);
    auto instructions = parse_program(parser);
    
    bool first_in_file = true;
    for (size_t i = 0; i < instructions.size(); i++) {
        const auto& inst = instructions[i];
        if (inst.opcode != ".") {
            int op_code = 0;
            if (inst.opcode == "msubleq") op_code = 0;
            else if (inst.opcode == "rsubleq") op_code = 1;
            else if (inst.opcode == "ldorst") op_code = 2;
            
            if (!first_in_file) std::cout << "\n";
            std::cout << op_code;
            first_in_file = false;
            for (const auto& item : inst.items) {
                std::cout << " " << item.expr->eval(item.eval_address);
            }
        } else {
            if (inst.items.empty()) continue;
            if (!first_in_file) std::cout << "\n";
            first_in_file = false;
            for (size_t j = 0; j < inst.items.size(); j++) {
                if (j > 0) std::cout << " ";
                std::cout << inst.items[j].expr->eval(inst.items[j].eval_address);
            }
        }
    }
    if (!first_in_file) std::cout << "\n";
    return 0;
}
