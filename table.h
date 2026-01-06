#ifndef TABLE_H_
#define TABLE_H_

#include <stdlib.h>
#include "genbase.h"

#define sizeof_member(type, member) sizeof(((type *)0)->member)

typedef enum
{
    EXECUTE_SUCCESS,
    EXECUTE_TABLE_FULL
} ExecuteResult;

typedef struct Table Table;
typedef struct Pager Pager;

ExecuteResult execute_statement(Statement *statement, Table *table);
Table *new_table();
void free_table(Table *table);

#endif