#include <stdio.h>
#include <stdbool.h>
#include <limits.h>
#include <stdlib.h>

#pragma warning (disable:4996) // C4996 scanf uyarısını kapatmak için

typedef enum {
	STATE_START,
	STATE_NUMBER,
	STATE_OPERATOR,
	STATE_SPACE,
	STATE_ERROR,
	STATE_COUNT
} State;

typedef enum {
	CLASS_DIGIT,
	CLASS_PLUS,
	CLASS_MINUS,
	CLASS_MULTIPLY,
	CLASS_DIVIDE,
	CLASS_SPACE,
	CLASS_OTHER,
	CLASS_COUNT
} CharClass;

static const State transition_table[STATE_COUNT][CLASS_COUNT] = {
	//					DIGIT			PLUS			MINUS			MULTIPLY		DIVIDE			SPACE			OTHER
	[STATE_START]	= {STATE_NUMBER,	STATE_ERROR,	STATE_ERROR,	STATE_ERROR,	STATE_ERROR,	STATE_START,	STATE_ERROR},
	[STATE_NUMBER]	= {STATE_NUMBER,	STATE_OPERATOR,	STATE_OPERATOR,	STATE_OPERATOR,	STATE_OPERATOR,	STATE_SPACE,	STATE_ERROR},
	[STATE_OPERATOR]= {STATE_NUMBER,	STATE_ERROR,	STATE_ERROR,	STATE_ERROR,	STATE_ERROR,	STATE_OPERATOR,	STATE_ERROR},
	[STATE_SPACE]	= {STATE_ERROR,		STATE_OPERATOR, STATE_OPERATOR, STATE_OPERATOR,	STATE_OPERATOR,	STATE_SPACE,	STATE_ERROR},
	[STATE_ERROR]	= {STATE_ERROR,		STATE_ERROR,	STATE_ERROR,	STATE_ERROR,	STATE_ERROR,	STATE_ERROR,	STATE_ERROR}
};

typedef enum {
	TOKEN_NUMBER,
	TOKEN_PLUS,
	TOKEN_MINUS,
	TOKEN_MULTIPLY,
	TOKEN_DIVIDE,
	TOKEN_END
} TokenType;

typedef struct {
	TokenType type;
	int value;
} Token;

typedef struct {
	Token* data;
	size_t count;
	size_t capacity;
} TokenList;

typedef struct {
	const Token* tokens;
	size_t pos;
	bool has_error;
} Parser;

static Token peek(const Parser* p) {
	return p->tokens[p->pos];
}

static Token advance(Parser* p) {
	Token t = p->tokens[p->pos];
	if (t.type != TOKEN_END) p->pos++;
	return t;
}

static int parse_primary(Parser* p) {
	Token t = peek(p);
	if (t.type == TOKEN_NUMBER) {
		advance(p);
		return t.value;
	}
	p->has_error = true;
	return 0;
}

static int parse_term(Parser* p) {
	int left = parse_primary(p);
	if (p->has_error) return 0;

	while (peek(p).type == TOKEN_MULTIPLY || peek(p).type == TOKEN_DIVIDE) {
		Token op = advance(p);
		int right = parse_primary(p);
		if (p->has_error) return 0;

		if (op.type == TOKEN_MULTIPLY) left *= right;
		else {
			if (right == 0) {
				p->has_error = true;
				return 0;
			}
			left /= right;
		}
	}
	return left;
}

static int parse_expr(Parser* p) {
	int left = parse_term(p);
	if (p->has_error) return 0;

	while (peek(p).type == TOKEN_PLUS || peek(p).type == TOKEN_MINUS) {
		Token op = advance(p);
		int right = parse_term(p);
		if (p->has_error) return 0;
	
		if (op.type == TOKEN_PLUS) left += right;
		else left -= right;
	}
	return left;
}

bool evaluate(const TokenList* list, int* out_result) {
	Parser p = { .tokens = list->data, .pos = 0, .has_error = false };
	int val = parse_expr(&p);
	if (p.has_error || peek(&p).type != TOKEN_END) return false;
	*out_result = val;
	return true;
}

void token_list_init(TokenList* list) {
	list->data = NULL;
	list->count = 0;
	list->capacity = 0;
}

void token_list_free(TokenList* list) {
	free(list->data);
	list->data = NULL;
	list->count = 0;
	list->capacity = 0;
}

bool token_list_push(TokenList* list, Token token) {
	if (list->count >= list->capacity) {
		size_t new_cap = (list->capacity == 0) ? 16 : list->capacity * 2;
		if (new_cap<list->capacity || new_cap > SIZE_MAX / sizeof(Token)) return false;
		Token* new_data = realloc(list->data, new_cap * sizeof(Token));
		if (!new_data) return false;
		list->data = new_data;
		list->capacity = new_cap;
	}
	list->data[list->count++] = token;
	return true;
}

CharClass classify_char(char c) {
	unsigned char uc = (unsigned char)c; //negatif char güvenliği
	if (uc == '+')				return CLASS_PLUS;
	if (uc == '-')				return CLASS_MINUS;
	if (uc >= '0' && uc <= '9')	return CLASS_DIGIT;
	if (uc == ' ')				return CLASS_SPACE;
	if (uc == '*')				return CLASS_MULTIPLY;
	if (uc == '/')				return CLASS_DIVIDE;
	return CLASS_OTHER;
}

bool is_accepting(State s) {
	return s==STATE_NUMBER;
}

bool lexer(const char* input, TokenList* out) {
	State current = STATE_START;
	int num = 0;
	bool num_started = false;

	for (int i = 0;; i++) {
		char c = input[i];
		if (c == '\0') break;
		CharClass cls = classify_char(c);
		State next = transition_table[current][cls];

		if (next == STATE_ERROR) goto fail;

		if (current == STATE_NUMBER && cls != CLASS_DIGIT) {
			if (!token_list_push(out, (Token) { .type = TOKEN_NUMBER, .value = num })) goto fail;

			num = 0;
			num_started = false;
		}
		if (cls == CLASS_DIGIT) {
			int digit = c - '0';
			if (num > (INT_MAX - digit) / 10) goto fail;
			num = num * 10 + digit;
			num_started = true;
		}
		else if (cls == CLASS_PLUS || cls == CLASS_MINUS || cls == CLASS_MULTIPLY || cls == CLASS_DIVIDE) {
			TokenType t;
			switch (cls) {
			case CLASS_PLUS:	t = TOKEN_PLUS;		break;
			case CLASS_MINUS:	t = TOKEN_MINUS;	break;
			case CLASS_MULTIPLY:t = TOKEN_MULTIPLY; break;
			case CLASS_DIVIDE:	t = TOKEN_DIVIDE;	break;
			}
			if (!token_list_push(out, (Token){.type = t, .value=0})) goto fail;
		}
		current = next;
	}
	if (!is_accepting(current)) goto fail;
	if (num_started) {
		if (!token_list_push(out, (Token) { .type = TOKEN_NUMBER, .value = num })) goto fail;
	}
	if (!token_list_push(out, (Token) { .type = TOKEN_END, .value = 0 })) goto fail;
	return true;
fail:
	token_list_free(out);
	return false;
}

void print_tokens(Token tokens[], size_t count)
{
	for (size_t i = 0; i < count; i++) {
		switch (tokens[i].type) {
		case TOKEN_NUMBER:
			printf("NUMBER(%d)\n", tokens[i].value);
			break;
		case TOKEN_PLUS:
			printf("PLUS\n");
			break;
		case TOKEN_MINUS:
			printf("MINUS\n");
			break;
		case TOKEN_MULTIPLY:
			printf("MULTIPLY\n");
			break;
		case TOKEN_DIVIDE:
			printf("DIVIDE\n");
			break;
		}
	}
}

bool calculate(const char* input, int* result) {
	TokenList tokens;
	token_list_init(&tokens);
	if (!lexer(input, &tokens)) return false;
	bool ok = evaluate(&tokens, result);
	token_list_free(&tokens);
	return ok;
}

int main() {
	char buf[256];
	int result;
	printf("Islem: ");
	// baştaki boşluk önceki newline'ı atlar %255[^\n] boşluklar dahil tum satırı okur
	if (scanf(" %255[^\n]", buf) == 1 && calculate(buf, &result)) {
		printf("Sonuc: %d\n", result);
	}
	else {
		printf("Gecersiz ifade\n");
	}
	return 0;
}