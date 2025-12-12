#ifndef SIOM_H
#define SIOM_H

#include <stdint.h>

#define SIOM_MAX_DEPTH (8)

enum siom_type
{
  SIOM_UNKNOWN=0,
  SIOM_IDENTIFIER=1,
  SIOM_SYMBOL=2,
  SIOM_LIST=3,
  SIOM_INTEGER=4,
  SIOM_NUMBER=5,
};

typedef struct siom_node siom_node;

typedef struct siom_list
{
  siom_node *eldest;
  char opening;
} siom_list;

typedef struct siom_view
{
  const char *data;
  size_t size;
} siom_view;

struct siom_node
{
  union
  {
    siom_view view;
    siom_list list;
    uint64_t integer;
    long double number;
  } data;
  
  siom_node *next;
  enum siom_type type;
};

typedef struct siom_reader
{
  siom_node *pool_start;
  size_t count;
  size_t pool_count;

  /* settings */
  const char **symbols;
} siom_reader;

void siom_set_pool(siom_reader *r, siom_node *pool_start, size_t count);
void siom_default_reader(siom_reader *r);

/* assumes that source is the full data instead of partial data */
siom_node *siom_read(siom_reader *r, const char *source, 
    size_t source_size);

#endif
