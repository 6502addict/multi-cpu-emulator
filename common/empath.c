#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <unistd.h>
#include <dirent.h>
#include <ctype.h>

#include "empath.h"

#define TARGET_SIZE 32

static char root[PATH_MAX];
static int  root_ready = 0;
static char target_name[TARGET_SIZE] = "";

const char *
em_root(void) {
  const char *env;
  size_t      length;

  if (root_ready)
    return root;
  env = getenv("EMPATH");
  if (env != NULL && env[0] != '\0')
    snprintf(root, sizeof(root), "%s", env);
  else if ((env = getenv("HOME")) != NULL && env[0] != '\0')
    snprintf(root, sizeof(root), "%s/em", env);
  else
    snprintf(root, sizeof(root), ".");
  // no trailing slash, but keep "/" alone
  length = strlen(root);
  while (length > 1 && root[length - 1] == '/')
    root[--length] = '\0';
  root_ready = 1;
  return root;
}

void
em_set_target(const char *name) {
  if (name == NULL)
    name = "";
  snprintf(target_name, sizeof(target_name), "%s", name);
}

const char *
em_target(void) {
  return target_name;
}

int
em_is_explicit(const char *name) {
#ifdef _WIN32
  if (name[0] == '\\' || (name[0] != '\0' && name[1] == ':') ||
      strncmp(name, ".\\", 2) == 0 || strncmp(name, "..\\", 3) == 0)
    return 1;
#endif
  return name[0] == '/' ||
         strncmp(name, "./",  2) == 0 ||
         strncmp(name, "../", 3) == 0;
}

// the result of an snprintf() that must fit in the buffer
static char *
check(int written, char *buf, size_t size, const char *name) {
  if (written < 0 || (size_t) written >= size) {
    fprintf(stderr, "em: path too long: %s\n", name);
    return NULL;
  }
  return buf;
}

static int
exists(const char *path) {
  return access(path, R_OK) == 0;
}

char *
em_path(const char *name, char *buf, size_t size) {
  int written;

  if (name == NULL || buf == NULL || size == 0)
    return NULL;
  if (em_is_explicit(name))
    written = snprintf(buf, size, "%s", name);
  else
    written = snprintf(buf, size, "%s/%s", em_root(), name);
  return check(written, buf, size, name);
}

// A name without any "/" is looked for in machines/<target>/<kind>/ and then in common/<kind>/.
// The path of the machine is returned when the file is in none of them, so that the message of the
// caller shows where the file was expected.  With need_target, a missing target is an error unless
// the file is in common/.
static char *
resource_path(const char *kind, const char *target, const char *name, int need_target,
              char *buf, size_t size) {
  char machine_path[PATH_MAX];
  char common_path[PATH_MAX];
  int  written;

  if (target == NULL || target[0] == '\0')
    target = target_name;
  written = snprintf(common_path, sizeof(common_path), "%s/common/%s/%s", em_root(), kind, name);
  if (written < 0 || (size_t) written >= sizeof(common_path))
    return check(-1, buf, size, name);
  if (target[0] == '\0') {
    if (need_target && !exists(common_path)) {
      fprintf(stderr, "em: %s '%s': no target (run a script of machines/<machine>/config/, or call monitor.target())\n",
              kind, name);
      return NULL;
    }
    written = snprintf(buf, size, "%s", common_path);
    return check(written, buf, size, name);
  }
  written = snprintf(machine_path, sizeof(machine_path), "%s/machines/%s/%s/%s", em_root(), target, kind, name);
  if (written < 0 || (size_t) written >= sizeof(machine_path))
    return check(-1, buf, size, name);
  if (exists(machine_path) || !exists(common_path))
    written = snprintf(buf, size, "%s", machine_path);
  else
    written = snprintf(buf, size, "%s", common_path);
  return check(written, buf, size, name);
}

static char *
data_path(const char *kind, const char *target, const char *name, char *buf, size_t size) {
  if (name == NULL || buf == NULL || size == 0)
    return NULL;
  if (em_is_explicit(name) || strchr(name, '/') != NULL)
    return em_path(name, buf, size);
  return resource_path(kind, target, name, 1, buf, size);
}

char *
em_rom_path(const char *target, const char *name, char *buf, size_t size) {
  return data_path("roms", target, name, buf, size);
}

char *
em_disk_path(const char *target, const char *name, char *buf, size_t size) {
  return data_path("disks", target, name, buf, size);
}

char *
em_software_path(const char *target, const char *name, char *buf, size_t size) {
  return data_path("softwares", target, name, buf, size);
}

char *
em_lib_path(const char *dir, const char *ext, const char *name, char *buf, size_t size) {
  char   file[PATH_MAX];
  size_t length, ext_length;

  if (name == NULL || buf == NULL || size == 0)
    return NULL;
  if (em_is_explicit(name) || strchr(name, '/') != NULL)
    return em_path(name, buf, size);
  length     = strlen(name);
  ext_length = strlen(ext);
  if (length >= ext_length && strcmp(name + length - ext_length, ext) == 0)
    ext = "";
  if (snprintf(file, sizeof(file), "%s%s", name, ext) >= (int) sizeof(file)) {
    fprintf(stderr, "em: path too long: %s\n", name);
    return NULL;
  }
  return resource_path(dir, NULL, file, 0, buf, size);
}

// "machines/altair/config/dcdd.js" or ".../machines/altair/config/dcdd.js" : sets the target altair
static void
target_from_path(const char *path) {
  const char *start = path;
  const char *found;
  const char *slash;
  char        machine[TARGET_SIZE];
  size_t      length;

  while ((found = strstr(start, "machines/")) != NULL) {
    if (found == path || found[-1] == '/') {
      found += strlen("machines/");
      slash  = strchr(found, '/');
      if (slash != NULL && strncmp(slash, "/config/", 8) == 0) {
        length = (size_t) (slash - found);
        if (length > 0 && length < sizeof(machine)) {
          memcpy(machine, found, length);
          machine[length] = '\0';
          em_set_target(machine);
          return;
        }
      }
    }
    start = found + 1;
  }
}

// 1 if machines/<machine>/config/<config>[.js] exists
static int
config_exists(const char *machine, const char *config) {
  char path[PATH_MAX];
  int  written;

  written = snprintf(path, sizeof(path), "%s/machines/%s/config/%s%s", em_root(), machine, config,
                     (strlen(config) >= 3 && strcmp(config + strlen(config) - 3, ".js") == 0) ? "" : ".js");
  return written > 0 && (size_t) written < sizeof(path) && exists(path);
}

char *
em_config_path(const char *name, char *buf, size_t size) {
  int         written;
  size_t      length;
  const char *extension;
  const char *slash;
  char        machine[TARGET_SIZE];
  char        config[PATH_MAX];
  char       *result;

  if (name == NULL || buf == NULL || size == 0)
    return NULL;
#ifdef _WIN32
  {
    static char slashes[PATH_MAX];                 // the same name with / only
    char       *c;

    snprintf(slashes, sizeof(slashes), "%s", name);
    for (c = slashes; *c != '\0'; c++)
      if (*c == '\\')
        *c = '/';
    name = slashes;
  }
#endif
  length    = strlen(name);
  extension = (length >= 3 && strcmp(name + length - 3, ".js") == 0) ? "" : ".js";
  slash     = strchr(name, '/');

  // a path : used as it is
  if (em_is_explicit(name) || strncmp(name, "machines/", 9) == 0) {
    written = snprintf(buf, size, "%s%s", name, extension);
    result  = check(written, buf, size, name);
    if (result != NULL)
      target_from_path(buf);
    return result;
  }

  // machine/config, or machine alone (machine/machine)
  if (slash != NULL) {
    if ((size_t) (slash - name) >= sizeof(machine)) {
      fprintf(stderr, "em: bad machine name in '%s'\n", name);
      return NULL;
    }
    memcpy(machine, name, (size_t) (slash - name));
    machine[slash - name] = '\0';
    snprintf(config, sizeof(config), "%s", slash + 1);
    // "altair/dcdd" finds altair-dcdd.js when there is no dcdd.js
    if (!config_exists(machine, config)) {
      char prefixed[PATH_MAX];

      if (snprintf(prefixed, sizeof(prefixed), "%s-%s", machine, config) < (int) sizeof(prefixed) &&
          config_exists(machine, prefixed))
        snprintf(config, sizeof(config), "%s", prefixed);
    }
  } else {
    snprintf(machine, sizeof(machine), "%s", name);
    snprintf(config, sizeof(config), "%s", name);
    if (length >= 3 && strcmp(name + length - 3, ".js") == 0)
      machine[length - 3] = '\0';
    // "altair-dcdd" is also accepted: the machine is the part before the first '-', and the
    // script is machines/altair/config/altair-dcdd.js or, if there is none, config/dcdd.js
    if (!config_exists(machine, config) && strchr(machine, '-') != NULL) {
      char *dash = strchr(machine, '-');

      *dash = '\0';
      if (!config_exists(machine, config))
        snprintf(config, sizeof(config), "%s", name + (dash - machine) + 1);
    }
  }
  written = snprintf(buf, size, "%s/machines/%s/config/%s%s", em_root(), machine, config,
                     (strlen(config) >= 3 && strcmp(config + strlen(config) - 3, ".js") == 0) ? "" : ".js");
  result = check(written, buf, size, name);
  if (result == NULL)
    return NULL;
  if (!exists(buf)) {
    fprintf(stderr, "em: no configuration script '%s' (expected %s)\n", name, buf);
    return NULL;
  }
  em_set_target(machine);
  return result;
}

// ---------------------------------------------------------------------------------------------
// the list of the configuration scripts
// ---------------------------------------------------------------------------------------------

#define LIST_NAME_SIZE 128
#define LIST_DESC_SIZE 160

typedef struct {
  char name[LIST_NAME_SIZE];
  char description[LIST_DESC_SIZE];
} ConfigEntry;

// The description is the first line of the first comment of the script, when this comment starts
// the file (a "use strict" line may come first):
//   /* MITS Altair 8800, 88-DCDD disk controller
//      the other lines are for the reader of the file */
static void
read_description(const char *path, char *description, size_t size) {
  char    text[4096];
  size_t  count;
  char   *cursor;
  char   *end;
  FILE   *file;

  description[0] = '\0';
  file = fopen(path, "r");
  if (file == NULL)
    return;
  count = fread(text, 1, sizeof(text) - 1, file);
  fclose(file);
  text[count] = '\0';

  cursor = text;
  while (isspace((unsigned char) *cursor))
    cursor++;
  if (strncmp(cursor, "\"use strict\"", 12) == 0 || strncmp(cursor, "'use strict'", 12) == 0) {
    cursor += 12;
    while (*cursor == ';' || isspace((unsigned char) *cursor))
      cursor++;
  }
  if (strncmp(cursor, "/*", 2) != 0)
    return;
  cursor += 2;
  // skip the stars and the blanks (and the empty lines) before the text
  while (*cursor == '*' || isspace((unsigned char) *cursor))
    cursor++;
  end = cursor;
  while (*end != '\0' && *end != '\n' && *end != '\r' && strncmp(end, "*/", 2) != 0)
    end++;
  while (end > cursor && (isspace((unsigned char) end[-1]) || end[-1] == '*'))
    end--;
  count = (size_t) (end - cursor);
  if (count >= size)
    count = size - 1;
  memcpy(description, cursor, count);
  description[count] = '\0';
}

static int
compare_entries(const void *left, const void *right) {
  return strcmp(((const ConfigEntry *) left)->name, ((const ConfigEntry *) right)->name);
}

// the name to give to em for machines/<machine>/config/<file>.js
static void
list_name(const char *machine, const char *file, char *name, size_t size) {
  char   config[PATH_MAX];
  size_t length;
  size_t machine_length = strlen(machine);

  snprintf(config, sizeof(config), "%s", file);
  length = strlen(config);
  if (length >= 3 && strcmp(config + length - 3, ".js") == 0)
    config[length - 3] = '\0';
  if (strcmp(config, machine) == 0)
    snprintf(name, size, "%s", machine);
  else if (strncmp(config, machine, machine_length) == 0 && config[machine_length] == '-')
    snprintf(name, size, "%s/%s", machine, config + machine_length + 1);
  else
    snprintf(name, size, "%s/%s", machine, config);
}

int
em_list_configs(FILE *out, const char *only_machine) {
  char          path[PATH_MAX];
  DIR          *machines;
  struct dirent *machine_entry;
  ConfigEntry  *entries = NULL;
  int           count = 0;
  int           capacity = 0;
  int           index;
  size_t        width = 0;

  if (snprintf(path, sizeof(path), "%s/machines", em_root()) >= (int) sizeof(path)) {
    fprintf(stderr, "em: path too long: %s/machines\n", em_root());
    return 0;
  }
  machines = opendir(path);
  if (machines == NULL) {
    fprintf(stderr, "em: no directory '%s'\n", path);
    return 0;
  }
  while ((machine_entry = readdir(machines)) != NULL) {
    DIR           *configs;
    struct dirent *config_entry;
    size_t         length;

    if (machine_entry->d_name[0] == '.')
      continue;
    if (only_machine != NULL && strcmp(only_machine, machine_entry->d_name) != 0)
      continue;
    if (snprintf(path, sizeof(path), "%s/machines/%s/config", em_root(), machine_entry->d_name) >= (int) sizeof(path))
      continue;
    configs = opendir(path);
    if (configs == NULL)
      continue;
    while ((config_entry = readdir(configs)) != NULL) {
      char file[PATH_MAX];

      length = strlen(config_entry->d_name);
      if (length < 4 || strcmp(config_entry->d_name + length - 3, ".js") != 0 || config_entry->d_name[0] == '.')
        continue;
      if (count == capacity) {
        ConfigEntry *bigger;

        capacity = (capacity == 0) ? 32 : capacity * 2;
        bigger = realloc(entries, (size_t) capacity * sizeof(ConfigEntry));
        if (bigger == NULL) {
          closedir(configs);
          closedir(machines);
          free(entries);
          return 0;
        }
        entries = bigger;
      }
      list_name(machine_entry->d_name, config_entry->d_name, entries[count].name, sizeof(entries[count].name));
      if (snprintf(file, sizeof(file), "%s/%s", path, config_entry->d_name) < (int) sizeof(file))
        read_description(file, entries[count].description, sizeof(entries[count].description));
      else
        entries[count].description[0] = '\0';
      if (strlen(entries[count].name) > width)
        width = strlen(entries[count].name);
      count++;
    }
    closedir(configs);
  }
  closedir(machines);
  qsort(entries, (size_t) count, sizeof(ConfigEntry), compare_entries);
  for (index = 0; index < count; index++)
    fprintf(out, "  %-*s  %s\n", (int) width, entries[index].name, entries[index].description);
  free(entries);
  return count;
}
