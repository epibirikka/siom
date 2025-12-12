#include <stdio.h>
#include <string.h>
#include "siom/siom.h"

void tab(FILE *fp, unsigned short count)
{
  for (unsigned short idx=0; idx<count; ++idx)
    fprintf(fp, "  ");
}

void walk_tree(const siom_node *node, FILE *fp, unsigned short count)
{
  if (node == NULL) return;
  tab(fp, count);

  switch (node->type)
  {
    case SIOM_LIST:
    {
      const siom_node *eldest;
      eldest = node->data.list.eldest;

      tab(fp, count);
      fprintf(fp, "- list '%c':\n", node->data.list.opening);

      for (const siom_node *n=eldest; n != NULL; n=n->next)
        walk_tree(n, fp, count+1);
    } break;
    case SIOM_INTEGER:
    {
      tab(fp, count);
      fprintf(fp, "- i %lu\n", 
          node->data.integer);
    } break;
    case SIOM_NUMBER:
    {
      tab(fp, count);
      fprintf(fp, "- f %.04Lf\n", 
          node->data.number);
    } break;
    case SIOM_IDENTIFIER:
    {
      tab(fp, count);
      fprintf(fp, "- id: %.*s\n", 
          (int)node->data.view.size,
          node->data.view.data);
    } break;
    case SIOM_SYMBOL:
    {
      tab(fp, count);
      fprintf(fp, "- symbol: \"%.*s\"\n", 
          (int)node->data.view.size,
          node->data.view.data);
    } break;
    default:
    {
      tab(fp, count);
      fprintf(fp, "- unknown: %p\n", node);
    }
      break;
  }
}

int main()
{
#define NODE_LIMIT (1024)
  static siom_node node_pool[NODE_LIMIT] = {};
  siom_reader reader = {};

  printf("s-expresion axoim lib demo\n"
         "counting %d nodes of %zu = %zu bytes\n",
         NODE_LIMIT, sizeof(siom_node), sizeof(node_pool));

#define INPUT_SIZE (1024)
  char buffer[INPUT_SIZE];
  size_t length = 0;

  siom_default_reader(&reader);

  for (;;)
  {
    printf("-> ");
    if (fgets(buffer, INPUT_SIZE, stdin) == NULL)
      break;
    length = strlen(buffer) - 1;


    siom_set_pool(&reader, node_pool, NODE_LIMIT);
    const siom_node *root = siom_read(&reader, buffer, length);

    printf("got %zu/%d characters\n" "created %zu nodes\n", 
        length, INPUT_SIZE, reader.count);

    printf("walking list:\n");
    walk_tree(root, stdout, 0);
  }

  return 0;
}
