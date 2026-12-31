#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "tokenizer.h"

struct word {
  char *text;
  int redirect;
};

struct tokens {
  size_t count;
  char *storage;
  struct word words[];
};

struct tokens *tokenize(const char *line) {
  if (!line)
    return NULL;
  size_t length = strlen(line);
  struct tokens *tokens = calloc(1, sizeof(*tokens) + length * sizeof(struct word));
  if (!tokens)
    return NULL;
  /* Each input character can produce at most one word and one terminator. */
  tokens->storage = malloc(2 * length + 1);
  if (!tokens->storage) {
    free(tokens);
    return NULL;
  }

  char *out = tokens->storage;
  while (*line) {
    if (isspace((unsigned char)*line)) {
      line++;
      continue;
    }
    struct word *word = &tokens->words[tokens->count++];
    word->text = out;
    if (*line == '<' || *line == '>') {
      word->redirect = 1;
      char op = *line++;
      *out++ = op;
      if (op == '>' && *line == '>')
        *out++ = *line++;
    } else {
      char quote = 0;
      while (*line) {
        char c = *line;
        if (!quote && (isspace((unsigned char)c) || c == '<' || c == '>'))
          break;
        line++;
        if (!quote && (c == '\'' || c == '"')) {
          quote = c;
        } else if (c == quote) {
          quote = 0;
        } else if (c == '\\' && quote != '\'' &&
                   (!quote || *line == '"' || *line == '\\')) {
          if (!*line)
            goto invalid;
          *out++ = *line++;
        } else {
          *out++ = c;
        }
      }
      if (quote)
        goto invalid;
    }
    *out++ = '\0';
  }
  return tokens;

invalid:
  tokens_destroy(tokens);
  errno = EINVAL;
  return NULL;
}

size_t tokens_get_length(struct tokens *tokens) {
  return tokens ? tokens->count : 0;
}

char *tokens_get_token(struct tokens *tokens, size_t n) {
  return n < tokens_get_length(tokens) ? tokens->words[n].text : NULL;
}

int tokens_is_redirect(struct tokens *tokens, size_t index) {
  return index < tokens_get_length(tokens) && tokens->words[index].redirect;
}

void tokens_destroy(struct tokens *tokens) {
  if (tokens) {
    free(tokens->storage);
    free(tokens);
  }
}
