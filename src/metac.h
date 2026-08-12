#ifndef META_C_H
#define META_C_H

/*
    ============================================================
        MetaC - Biblioteca Completa de Metaprogramacao em C
    ============================================================

    Autor: ChatGPT
    Linguagem dos comentarios: Portugues (pt-BR)
    Compatibilidade:
        - C99+
        - GCC
        - Clang
        - MSVC (parcial)

    Recursos:
        - Concatenacao de tokens
        - Expansao forcada
        - Logica booleana
        - Condicionais
        - Deteccao de argumentos vazios
        - FOR_EACH
        - MAP
        - REPEAT
        - ENUMERACAO automatica
        - Geracao de structs
        - Geracao de funcoes
        - X-Macros helpers
        - Reflection basica
        - DSLs de compilacao
        - Programacao funcional em macros
        - DEFER / OBSTRUCT / EVAL
        - Recursao preprocessada
        - Metaprogramacao baseada em _Generic

    ============================================================
*/

/* ============================================================
    EXPANSAO BASICA
============================================================ */

#define META_EMPTY()
#define META_DEFER(id) id META_EMPTY()
#define META_OBSTRUCT(...) __VA_ARGS__ META_DEFER(META_EMPTY)()

#define META_EXPAND(...) __VA_ARGS__

#define META_EVAL(...) META_EVAL1024(__VA_ARGS__)

#define META_EVAL1024(...) META_EVAL512(META_EVAL512(__VA_ARGS__))
#define META_EVAL512(...)  META_EVAL256(META_EVAL256(__VA_ARGS__))
#define META_EVAL256(...)  META_EVAL128(META_EVAL128(__VA_ARGS__))
#define META_EVAL128(...)  META_EVAL64(META_EVAL64(__VA_ARGS__))
#define META_EVAL64(...)   META_EVAL32(META_EVAL32(__VA_ARGS__))
#define META_EVAL32(...)   META_EVAL16(META_EVAL16(__VA_ARGS__))
#define META_EVAL16(...)   META_EVAL8(META_EVAL8(__VA_ARGS__))
#define META_EVAL8(...)    META_EVAL4(META_EVAL4(__VA_ARGS__))
#define META_EVAL4(...)    META_EVAL2(META_EVAL2(__VA_ARGS__))
#define META_EVAL2(...)    META_EVAL1(META_EVAL1(__VA_ARGS__))
#define META_EVAL1(...)    __VA_ARGS__

/* ============================================================
    CONCATENACAO E STRING
============================================================ */

#define META_CAT(a, b) META_CAT_I(a, b)
#define META_CAT_I(a, b) a##b

#define META_CAT3(a, b, c) META_CAT(META_CAT(a, b), c)
#define META_CAT4(a, b, c, d) META_CAT(META_CAT3(a, b, c), d)
#define META_CAT5(a, b, c, d, e) META_CAT(META_CAT4(a, b, c, d), e)

#define META_STR(x) META_STR_I(x)
#define META_STR_I(x) #x

/* ============================================================
    CONTAGEM DE ARGUMENTOS
============================================================ */

#define META_ARG_N( \
      _1,  _2,  _3,  _4,  _5,  _6,  _7,  _8,  _9, _10, \
     _11, _12, _13, _14, _15, _16, _17, _18, _19, _20, \
     _21, _22, _23, _24, _25, _26, _27, _28, _29, _30, \
     _31, _32, _33, _34, _35, _36, _37, _38, _39, _40, \
     _41, _42, _43, _44, _45, _46, _47, _48, _49, _50, \
     _51, _52, _53, _54, _55, _56, _57, _58, _59, _60, \
     _61, _62, _63, N, ...) N

#define META_RSEQ_N() \
     63,62,61,60,59,58,57,56,55,54,53,52,51,50, \
     49,48,47,46,45,44,43,42,41,40,39,38,37,36, \
     35,34,33,32,31,30,29,28,27,26,25,24,23,22, \
     21,20,19,18,17,16,15,14,13,12,11,10,9,8, \
     7,6,5,4,3,2,1,0

#define META_NARG_(...) META_ARG_N(__VA_ARGS__)
#define META_NARG(...) META_NARG_(__VA_ARGS__, META_RSEQ_N())

/* ============================================================
    BOOLEANOS
============================================================ */

#define META_PROBE(x) x, 1
#define META_CHECK(...) META_CHECK_N(__VA_ARGS__, 0)
#define META_CHECK_N(x, n, ...) n

#define META_NOT(x) META_CHECK(META_CAT(META_NOT_, x))
#define META_NOT_0 META_PROBE(~)

#define META_BOOL(x) META_NOT(META_NOT(x))

#define META_IF(c) META_CAT(META_IF_, META_BOOL(c))
#define META_IF_1(t, f) t
#define META_IF_0(t, f) f

#define META_WHEN(c) META_IF(c)(META_EXPAND, META_EMPTY)

/* ============================================================
    COMPARACAO
============================================================ */

#define META_COMPL(b) META_CAT(META_COMPL_, b)
#define META_COMPL_0 1
#define META_COMPL_1 0

#define META_BITAND(x) META_CAT(META_BITAND_, x)
#define META_BITAND_0(y) 0
#define META_BITAND_1(y) y

/* ============================================================
    DETECCAO DE VAZIO
============================================================ */

#define META_HAS_COMMA(...) META_ARG_N(__VA_ARGS__, \
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, \
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, \
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, \
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0)

#define META_TRIGGER_PARENTHESIS_(...) ,

#define META_IS_EMPTY(...)                                           \
META_IS_EMPTY_I(                                                     \
    META_HAS_COMMA(__VA_ARGS__),                                     \
    META_HAS_COMMA(META_TRIGGER_PARENTHESIS_ __VA_ARGS__),           \
    META_HAS_COMMA(__VA_ARGS__ (/* vazio */)),                       \
    META_HAS_COMMA(META_TRIGGER_PARENTHESIS_ __VA_ARGS__ (/* vazio */)) \
)

#define META_PASTE5(_0,_1,_2,_3,_4) _0##_1##_2##_3##_4

#define META_IS_EMPTY_I(_0,_1,_2,_3) \
META_HAS_COMMA(META_PASTE5(META_IS_EMPTY_CASE_, _0, _1, _2, _3))

#define META_IS_EMPTY_CASE_0001 ,

/* ============================================================
    FOREACH
============================================================ */

#define META_FOREACH(macro, ...) \
    META_EVAL(META_FOREACH_I(macro, __VA_ARGS__))

#define META_FOREACH_I(macro, a1, ...) \
    macro(a1) \
    META_IF(META_BOOL(META_NARG(__VA_ARGS__)))( \
        META_OBSTRUCT(META_FOREACH_INDIRECT) () (macro, __VA_ARGS__), \
        META_EMPTY() \
    )

#define META_FOREACH_INDIRECT() META_FOREACH_I

/* ============================================================
    MAP
============================================================ */

#define META_MAP(macro, ...) \
    META_EVAL(META_MAP_I(macro, __VA_ARGS__))

#define META_MAP_I(macro, a1, ...) \
    macro(a1) \
    META_IF(META_BOOL(META_NARG(__VA_ARGS__)))( \
        META_OBSTRUCT(META_MAP_INDIRECT) () (macro, __VA_ARGS__), \
        META_EMPTY() \
    )

#define META_MAP_INDIRECT() META_MAP_I

/* ============================================================
    REPEAT
============================================================ */

#define META_REPEAT(count, macro, data) \
    META_CAT(META_REPEAT_, count)(macro, data)

#define META_REPEAT_0(m, d)
#define META_REPEAT_1(m, d)  m(0, d)
#define META_REPEAT_2(m, d)  META_REPEAT_1(m, d)  m(1, d)
#define META_REPEAT_3(m, d)  META_REPEAT_2(m, d)  m(2, d)
#define META_REPEAT_4(m, d)  META_REPEAT_3(m, d)  m(3, d)
#define META_REPEAT_5(m, d)  META_REPEAT_4(m, d)  m(4, d)
#define META_REPEAT_6(m, d)  META_REPEAT_5(m, d)  m(5, d)
#define META_REPEAT_7(m, d)  META_REPEAT_6(m, d)  m(6, d)
#define META_REPEAT_8(m, d)  META_REPEAT_7(m, d)  m(7, d)
#define META_REPEAT_9(m, d)  META_REPEAT_8(m, d)  m(8, d)
#define META_REPEAT_10(m, d) META_REPEAT_9(m, d)  m(9, d)
#define META_REPEAT_11(m, d) META_REPEAT_10(m, d) m(10, d)
#define META_REPEAT_12(m, d) META_REPEAT_11(m, d) m(11, d)
#define META_REPEAT_13(m, d) META_REPEAT_12(m, d) m(12, d)
#define META_REPEAT_14(m, d) META_REPEAT_13(m, d) m(13, d)
#define META_REPEAT_15(m, d) META_REPEAT_14(m, d) m(14, d)
#define META_REPEAT_16(m, d) META_REPEAT_15(m, d) m(15, d)

/* ============================================================
    ENUMS AUTOMATICOS
============================================================ */

#define META_ENUM_VALUE(x) x,
#define META_ENUM_STRING(x) #x,

#define META_DECLARE_ENUM(nome, ...) \
    typedef enum nome { \
        META_FOREACH(META_ENUM_VALUE, __VA_ARGS__) \
    } nome; \
    \
    static const char* nome##_to_string(nome valor) { \
        static const char* strings[] = { \
            META_FOREACH(META_ENUM_STRING, __VA_ARGS__) \
        }; \
        return strings[valor]; \
    }

/* ============================================================
    GERACAO DE STRUCTS
============================================================ */

#define META_FIELD(tipo, nome) tipo nome;

#define META_STRUCT(nome, ...) \
    typedef struct nome { \
        __VA_ARGS__ \
    } nome;

/* ============================================================
    GETTERS E SETTERS
============================================================ */

#define META_GETTER(tipo_struct, tipo, campo) \
    static inline tipo tipo_struct##_get_##campo(const tipo_struct* self) { \
        return self->campo; \
    }

#define META_SETTER(tipo_struct, tipo, campo) \
    static inline void tipo_struct##_set_##campo(tipo_struct* self, tipo valor) { \
        self->campo = valor; \
    }

#define META_PROPERTY(tipo_struct, tipo, campo) \
    META_GETTER(tipo_struct, tipo, campo) \
    META_SETTER(tipo_struct, tipo, campo)

/* ============================================================
    REFLECTION BASICA
============================================================ */

#define META_FIELD_INFO(tipo, nome) { #nome, sizeof(tipo), offsetof(tipo, nome) }

typedef struct MetaFieldInfo {
    const char* nome;
    unsigned long tamanho;
    unsigned long offset;
} MetaFieldInfo;

/* ============================================================
    X-MACROS
============================================================ */

#if defined(__GNUC__) || defined(__clang__)
    #define META_UNUSED __attribute__((unused))
#else
    #define META_UNUSED
#endif

#define META_X_ENUM_ITEM(x) x,
#define META_X_STRING_ITEM(x) #x,

#define META_X_DECLARE(nome, LISTA) \
    typedef enum nome { \
        LISTA(META_X_ENUM_ITEM) \
    } nome; \
    \
    static const char* nome##_str[] META_UNUSED = { \
        LISTA(META_X_STRING_ITEM) \
    };

/* ============================================================
    _Generic HELPERS
============================================================ */

#if __STDC_VERSION__ >= 201112L

#define META_TYPE_NAME(x) _Generic((x), \
    int: "int", \
    float: "float", \
    double: "double", \
    char: "char", \
    char*: "char*", \
    const char*: "const char*", \
    long: "long", \
    short: "short", \
    unsigned: "unsigned", \
    default: "unknown")

#define META_MAX(a, b) _Generic((a)+(b), \
    int: ((a) > (b) ? (a) : (b)), \
    float: ((a) > (b) ? (a) : (b)), \
    double: ((a) > (b) ? (a) : (b)), \
    default: ((a) > (b) ? (a) : (b)) \
)

#endif

/* ============================================================
    STATIC ASSERT
============================================================ */

#if __STDC_VERSION__ >= 201112L
    #define META_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#else
    #define META_STATIC_ASSERT(cond, msg) \
        typedef char META_CAT(static_assert_, __LINE__)[(cond)?1:-1]
#endif

/* ============================================================
    UTILITARIOS FUNCIONAIS
============================================================ */

#define META_ID(x) x
#define META_FIRST(a, ...) a
#define META_SECOND(a, b, ...) b
#define META_TAIL(a, ...) __VA_ARGS__

#define META_INC_0 1
#define META_INC_1 2
#define META_INC_2 3
#define META_INC_3 4
#define META_INC_4 5
#define META_INC_5 6
#define META_INC_6 7
#define META_INC_7 8
#define META_INC_8 9
#define META_INC_9 10
#define META_INC(x) META_CAT(META_INC_, x)

#define META_DEC_1 0
#define META_DEC_2 1
#define META_DEC_3 2
#define META_DEC_4 3
#define META_DEC_5 4
#define META_DEC_6 5
#define META_DEC_7 6
#define META_DEC_8 7
#define META_DEC_9 8
#define META_DEC_10 9
#define META_DEC(x) META_CAT(META_DEC_, x)

/* ============================================================
    DSL DE ESTADOS
============================================================ */

#define META_STATE_MACHINE(nome) \
    typedef struct nome nome; \
    struct nome

#define META_STATE(nome) void nome(void* self)

#define META_TRANSITION(proximo_estado) \
    do { estado_atual = proximo_estado; return; } while(0)

/* ============================================================
    LOOPS FUNCIONAIS
============================================================ */

#define META_TIMES_0(m)
#define META_TIMES_1(m) m(0)
#define META_TIMES_2(m) META_TIMES_1(m) m(1)
#define META_TIMES_3(m) META_TIMES_2(m) m(2)
#define META_TIMES_4(m) META_TIMES_3(m) m(3)
#define META_TIMES_5(m) META_TIMES_4(m) m(4)
#define META_TIMES_6(m) META_TIMES_5(m) m(5)
#define META_TIMES_7(m) META_TIMES_6(m) m(6)
#define META_TIMES_8(m) META_TIMES_7(m) m(7)
#define META_TIMES_9(m) META_TIMES_8(m) m(8)
#define META_TIMES_10(m) META_TIMES_9(m) m(9)

#define META_TIMES(n, macro) META_CAT(META_TIMES_, n)(macro)

/* ============================================================
    PADROES DE CODIGO
============================================================ */

#define META_SINGLETON(tipo, nome) \
    static tipo* nome##_instance = 0; \
    static inline tipo* nome##_get_instance(void) { \
        return nome##_instance; \
    }

#define META_ARRAY_COUNT(arr) (sizeof(arr) / sizeof((arr)[0]))

#define META_SWAP(tipo, a, b) \
    do { \
        tipo tmp = (a); \
        (a) = (b); \
        (b) = tmp; \
    } while(0)

/* ============================================================
    LOGGING META
============================================================ */

#include <stdio.h>
#include <stddef.h>

#define META_LOG_VAR(x) \
    printf("%s = %d\n", #x, (int)(x))

#define META_LOG_STR(x) \
    printf("%s = %s\n", #x, (x))

/* ============================================================
    EXEMPLOS DE USO
============================================================ */

/*

// ========================== ENUM =============================

META_DECLARE_ENUM(Cor,
    Vermelho,
    Verde,
    Azul
);

// ========================= STRUCT ============================

META_STRUCT(Pessoa,
    int idade;
    const char* nome;
)

META_PROPERTY(Pessoa, int, idade)

// ========================= FOREACH ===========================

#define PRINT_ITEM(x) printf(#x "\n");

META_FOREACH(PRINT_ITEM,
    banana,
    maca,
    pera
)

// ========================= REPEAT ============================

#define GEN_VAR(i, _) int var_##i;

META_REPEAT(5, GEN_VAR, _)

// ========================= _Generic ==========================

printf("%s\n", META_TYPE_NAME(10));
printf("%s\n", META_TYPE_NAME(10.5f));

*/

/* ============================================================
    FIM
============================================================ */

#endif
