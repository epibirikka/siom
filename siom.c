#include "siom/siom.h"

#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

void siom_default_reader(siom_reader *r)
{
  if (r == NULL) return;
  static const char *symbols[] = {"+", "-", "*", "/", "=", ">", 
                                  "<", ">=", "<=", "==", NULL};
  r->symbols = symbols;
}

void siom_set_pool(siom_reader *r, 
    siom_node *pool_start, size_t count)
{
  if (r == NULL) return;
  
  if (pool_start == NULL)
  {
    r->pool_start = NULL;
    r->pool_count = 0;
    return;
  }

  r->pool_start = pool_start;
  r->pool_count = count;
}

struct siom_debug
{
  const char *lstart;
  siom_node *parent;
  size_t lno;
  jmp_buf save;
};

struct number_data
{
  uint64_t whole;
  uint64_t fractional;
  size_t digits; /* fractional */
  const char *p;
};

enum symbol_type
{
  SYMBOL_=0,
  SYMBOL_CLOSING=1,
};

struct symbol_data
{
  const char *symbol;
  enum symbol_type type;
};

static void r_error(struct siom_debug d, const char *p, 
    const char *fmt, ...)
{
  if (fmt != NULL)
  {
    va_list a = {};
    va_start(a, fmt);

    if (p != NULL)
      fprintf(stderr, "siom [line %zu, %zu] ", d.lno+1, p - d.lstart + 1);
    else
      fprintf(stderr, "siom - ");

    vfprintf(stderr, fmt, a);
    fprintf(stderr, "\n");

    va_end(a);
  }

  longjmp(d.save, 1);
}

static const char *pass(struct siom_debug *debug, 
    const char *p)
{
  if (p == NULL) r_error(*debug, NULL, "p is null");

  const char *lstart = debug->lstart;

  for (; debug->lstart < p; debug->lstart++)
  {
    if (*debug->lstart == '\n')
    {
      lstart = debug->lstart;
      debug->lno++;
    }
  }

  debug->lstart = lstart;

  return p;
}

static int c_number(char c);
static int c_identifier(char c);

/* special functions */
static siom_view find_symbol(const char *p,
    const char **symbols)
{
  siom_view view = {};
  if (p == NULL) return view;
  if (symbols == NULL) return view;

  /* lazy agressive barebones string matcher */
  const char *last_symbol = NULL;

  for (view.size=1;; view.size++)
  {
    unsigned int match_count = 0;

    for (const char **symp=symbols; *symp != NULL; symp++)
    {
      const char *sym = *symp;

      /* i hope strncmp also stops at \0 */

      if (strncmp(sym, p, view.size))
        continue;

      match_count++;

      size_t l = strlen(sym);

      /* >= != > when checking first character */
      if (l != view.size)
        continue;

      last_symbol = p;
    }

    if (match_count <= 1)
    {
      if (match_count <= 0) view.size--;
      view.data = last_symbol;
      return view;
    }
  }

  return view; /* unreachable */
}

static void append(struct siom_debug dbg, 
    siom_node *list, siom_node *child)
{
  if (list == NULL) return;
  if (child == NULL) return;

  /* NOTE perhaps check if list is actually a list? */
  siom_node *eldest = list->data.list.eldest;

  if (eldest == NULL)
  {
    list->data.list.eldest = child;
    return;
  }

  /* single linked list append */
  for (siom_node *sibling=eldest;; sibling=sibling->next)
  {
    if (sibling->next == NULL)
    {
      sibling->next = child;
      return;
    }
  }
}

static siom_node *new_node(siom_reader *r, siom_node src)
{
  if (r->pool_start == NULL) return NULL;
  if (r->count >= r->pool_count) return NULL;
  siom_node *n = r->pool_start + r->count++;
  *n = src;
  return n;
}

#define FAILED_MESSAGE ("failed to allocate new node for %s")

static siom_node *new_number(struct siom_debug dbg,
    siom_reader *r, struct number_data nd)
{
  siom_node n_node = {};
  n_node.data.integer = nd.whole;
  n_node.type = SIOM_INTEGER;

  if (nd.digits > 0)
  {
    n_node.data.number = (long double)nd.whole + 
      (long double)nd.fractional * powl(10, -(int64_t)(nd.digits));
    n_node.type = SIOM_NUMBER;
  }

  siom_node *n = new_node(r, n_node);

  if (n == NULL)
    r_error(dbg, nd.p, FAILED_MESSAGE, "number");

  return n;
}

static siom_node *new_view(struct siom_debug dbg,
    siom_reader *r, siom_view view, enum siom_type type,
    const char *reason)
{
  siom_node n_node = {};
  n_node.data.view = view;
  n_node.type = type;

  siom_node *n = new_node(r, n_node);

  if (n == NULL)
    r_error(dbg, view.data, FAILED_MESSAGE, reason);

  return n;
}

/* extract functions */
static siom_view e_identifier(const char *start)
{
  for (const char *p=start; ; p++)
  {
    if (!(c_identifier(*p) || c_number(*p)))
      return (siom_view){.data=start, .size=p-start};
  }
  return (siom_view){.data=start, .size=0};
}

static struct number_data e_number(struct siom_debug dbg, 
    const char *start)
{
  int has_comma = 0;
  struct number_data nd = {};

  for (const char *p=start;; p++)
  {
    if (*p == '.')
    {
      if (has_comma)
        r_error(dbg, p, "remove second decimal point in number");
      else
        has_comma = 1;

      continue;
    }

    if (!c_number(*p)) 
    {
      return (struct number_data) {
        .whole=nd.whole,
        .fractional=nd.fractional,
        .digits=nd.digits,
        .p=p,
      };
    }

    uint64_t *n = &(nd.whole);
    
    if (has_comma)
    {
      n = &(nd.fractional);
      nd.digits++;
    }

    *n *= 10;
    *n += *p - '0';
  }

  /* unreachable */
  return (struct number_data){};
}

/* checks */

static int c_number(char c)
{
  return c >= '0' && c <= '9';
}

static int c_alphabet(char c)
{
  return (c >= 'a' && c <= 'z') ||
    (c >= 'A' && c <= 'Z');
}

static int c_identifier(char c)
{
  return c_alphabet(c) || c == '_';
}

static const siom_node NEW_LIST = {.type=SIOM_LIST};

static const char *skim_comment(const char *p)
{
  for (; p != NULL; p++)
    if (*p == '\n' || *p == '\0') return p;
  return NULL;
}

siom_node *siom_read(siom_reader *r, const char *source)
{
  if (r == NULL) return NULL;
  if (source == NULL) return NULL;

  r->count = 0; /* reset new pool index counter */

  const char *start = source;
  const char *p = start;

  siom_node *main = new_node(r, NEW_LIST);
  printf("start %p\n", main);

  struct siom_debug debug = {
    .lstart = source,
    .lno = 0,
    .parent = main,
  };

  /* TODO link nodes after creating them */
  siom_node *parentstack[SIOM_MAX_DEPTH+1] = {}; /* fencepost error prevention */
  char liststack[SIOM_MAX_DEPTH] = {};
  size_t listdepth = 0;

  if (!!setjmp(debug.save))
  {
    return NULL;
  }

  char openclose;

reentry:
  openclose = '\0';

  for (; p != NULL ;)
  {
    switch (*p)
    {
      case '\0': goto done;

      case '\n':
      {
        debug.lstart = p+1; /* after this */
        debug.lno++;
      }
      case ' ':
      case '\t':
      case '\r':
        goto proceed;

      /* comment */
      case '#':
        p = skim_comment(p);
        break;
      /* string */
      case '\'':
      case '"':
        fprintf(stderr, "TODO string and multiline strings\n");
        return NULL;

      case '(':
        if (openclose == '\0') openclose = ')';
      case '[':
        if (openclose == '\0') openclose = ']';
      case '{':
      {
        if (openclose == '\0') openclose = '}';
        if (listdepth >= SIOM_MAX_DEPTH)
        {
          r_error(debug, p, "listdepth exceeded %d",
              SIOM_MAX_DEPTH);
          return NULL; /* if goto fails */
        }


        siom_node *_parent = new_node(r, NEW_LIST);

        if (_parent == NULL)
        {
          r_error(debug, p, "failed to create parent node",
              SIOM_MAX_DEPTH);
          return NULL; /* if goto fails */
        }

        /* it has to be linked!! */
        append(debug, debug.parent, _parent);

        _parent->data.list.opening = *p;

        liststack[listdepth] = openclose;
        parentstack[listdepth+1] = debug.parent;
        listdepth++;
        p++;

        debug.parent = _parent;
        goto reentry;
      } break;

      case ')':
      case ']':
      case '}':
      {
        if (listdepth <= 0)
        {
          r_error(debug, p, "closing with '%c' without an opening",
              *p);
          return NULL; /* if goto fails */
        }

        char top = liststack[listdepth-1];

        if (top != *p)
        {
          r_error(debug, p, "expected list to close with '%c'",
              top);
          return NULL; /* if goto fails */
        }

        debug.parent = parentstack[listdepth];

        listdepth--;
        p++;

        goto reentry;
      } break;
      
      default:
      {
        if (c_number(*p)) 
        {
          struct number_data nd;
          nd = e_number(debug, p);
          siom_node *n = new_number(debug, r, nd);
          append(debug, debug.parent, n);
          p = pass(&debug, nd.p);
        }
        else if (c_identifier(*p))
        {
          siom_view view;
          siom_node *n;

          view = e_identifier(p);
          n = new_view(debug, r, view, 
              SIOM_IDENTIFIER, "identifier");
          append(debug, debug.parent, n);
          p = pass(&debug, view.data + view.size);
        }
        else 
        {
          siom_view view;
          siom_node *n;

          view = find_symbol(p, r->symbols);

          if (view.data == NULL || view.size <= 0)
          {
            r_error(debug, p, 
                "got unknown character: '%c' (%02x)", 
                *p, *p);
            return NULL;
          }

          n = new_view(debug, r, view,
              SIOM_SYMBOL, "symbol");
          append(debug, debug.parent, n);
          p = pass(&debug, view.data + view.size);
        }
      } break;
    }

    continue;
proceed:
    p++;
  }

done:
  if (listdepth > 0) /* make sure everything is closed*/
  {
    r_error(debug, p, "unclosed list; expected '%c' to close",
        liststack[listdepth-1]);
    return NULL;
  }

  return main;
}
