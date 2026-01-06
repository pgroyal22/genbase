#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#include "genbase.h"
#include "table.h"
#include "row.h"

#define TABLE_MAX_PAGES 100
const u_int32_t PAGE_SIZE = 4096;

// storing the row as (id | username | email)
const u_int32_t ID_SIZE = sizeof_member(Row, id);
const u_int32_t USERNAME_SIZE = sizeof_member(Row, username);
const u_int32_t EMAIL_SIZE = sizeof_member(Row, email);
const u_int32_t ID_OFFSET = 0;
const u_int32_t USERNAME_OFFSET = ID_OFFSET + ID_SIZE;
const u_int32_t EMAIL_OFFSET = USERNAME_OFFSET + USERNAME_SIZE;
const u_int32_t ROW_SIZE = ID_SIZE + USERNAME_SIZE + EMAIL_SIZE;

const u_int32_t ROWS_PER_PAGE = PAGE_SIZE / ROW_SIZE;
const u_int32_t TABLE_MAX_ROWS = ROWS_PER_PAGE * TABLE_MAX_PAGES;

struct Pager
{
    int file_descriptor;
    u_int32_t file_length;
    void *pages[TABLE_MAX_PAGES];
};

struct Table
{
    u_int32_t num_rows;
    struct Pager *Pager;
};

void *get_page(Pager *pager, u_int32_t page_num)
{
    if (page_num > TABLE_MAX_ROWS)
    {
        printf("Tried to fetch page out of bounds, % d > %d\n", page_num, TABLE_MAX_PAGES);
        exit(EXIT_FAILURE);
    }

    if (pager->pages[page_num] == NULL)
    {
        // page has not been allocated yet and is not in memory
        void *page = malloc(PAGE_SIZE);
        u_int32_t num_pages = pager->file_length / PAGE_SIZE;

        if (pager->file_length % PAGE_SIZE)
        {
            num_pages += 1;
        }

        if (page_num <= num_pages)
        {
            lseek(pager->file_descriptor, page_num * PAGE_SIZE, SEEK_SET);
            ssize_t bytes_read = read(pager->file_descriptor, page, PAGE_SIZE);
            if (bytes_read == -1)
            {
                printf("Error reading file %d\n", errno);
                exit(EXIT_FAILURE);
            }
        }
        pager->pages[page_num] = page;
    }
    return pager->pages[page_num];
}

void *_row_slot(Table *table, u_int32_t row_num)
{
    u_int32_t page_num = row_num / ROWS_PER_PAGE;
    void *page = table->pages[page_num];
    if (page == NULL)
    {
        page = table->pages[page_num] = malloc(PAGE_SIZE);
    }

    u_int32_t row_offset = row_num % ROWS_PER_PAGE;
    u_int32_t byte_offset = row_offset * ROW_SIZE;
    return page + byte_offset;
}

void _print_row(Row *row)
{
    printf("%d, %s, %s\n", row->id, row->username, row->email);
}

void _serialize_row(Row *source, void *destination)
{
    // stores rows as a single contiguous byte object with no padding
    memcpy(destination + ID_OFFSET, &(source->id), ID_SIZE);
    memcpy(destination + USERNAME_OFFSET, &(source->username), USERNAME_SIZE);
    memcpy(destination + EMAIL_OFFSET, &(source->email), EMAIL_SIZE);
}

void _deserialize_row(void *source, Row *destination)
{
    memcpy(&(destination->id), source + ID_OFFSET, ID_SIZE);
    memcpy(&(destination->username), source + USERNAME_OFFSET, USERNAME_SIZE);
    memcpy(&(destination->email), source + EMAIL_OFFSET, EMAIL_SIZE);
}

ExecuteResult _execute_insert(Statement *statement, Table *table)
{
    if (table->num_rows >= TABLE_MAX_ROWS)
    {
        return EXECUTE_TABLE_FULL;
    }

    Row *row_to_insert = &(statement->row_to_insert);
    void *slot = _row_slot(table, table->num_rows);

    _serialize_row(row_to_insert, slot);
    table->num_rows += 1;

    return EXECUTE_SUCCESS;
}

ExecuteResult _execute_select(Statement *statement, Table *table)
{
    Row row;
    for (u_int32_t i = 0; i < table->num_rows; i++)
    {
        _deserialize_row(_row_slot(table, i), &row);
        _print_row(&row);
    }
    return EXECUTE_SUCCESS;
}

ExecuteResult execute_statement(Statement *statement, Table *table)
{
    switch (statement->type)
    {
    case STATEMENT_INSERT:
        return _execute_insert(statement, table);
    case STATEMENT_SELECT:
        return _execute_select(statement, table);
    }
}

Pager *pager_open(const char *filename)
{
    int fd = open(filename, O_RDWR | O_CREAT | S_IWUSR | S_IRUSR);

    if (fd == -1)
    {
        printf("Unable to open file\n");
        exit(EXIT_FAILURE);
    }

    off_t file_length = lseek(fd, 0, SEEK_END);

    Pager *pager = malloc(sizeof(Pager));
    pager->file_descriptor = fd;
    pager->file_length = file_length;

    for (u_int32_t i = 0; i < TABLE_MAX_PAGES; i++)
    {
        pager->pages[i] = NULL;
    }

    return pager;
}

Table *
open_db(const char *filename)
{
    Pager *pager = pager_open(filename);
    Table *table = malloc(sizeof(Table));
    table->num_rows = pager->file_length / ROW_SIZE;
    table->Pager = pager;
    return table;
}

void free_table(Table *table)
{
    for (u_int32_t i = 0; table->pages[i]; i++)
    {
        free(table->pages[i]);
    }
    free(table);
}
