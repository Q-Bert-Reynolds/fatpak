#ifndef FATPAK_TERMINAL_PATH_H
#define FATPAK_TERMINAL_PATH_H
// Canonical absolute/relative paths, never truncated or allowed above SD root.
static unsigned char Resolve(const char* arg) {
  unsigned char n, size;
  if (*arg == '/') path[0] = 0;
  else Copy(path, state.cwd);
  n = Length(path);
  while (*arg) {
    if (*arg == '/') { ++arg; continue; }
    if (arg[0] == '.' && (!arg[1] || arg[1] == '/')) { ++arg; continue; }
    if (arg[0] == '.' && arg[1] == '.' && (!arg[2] || arg[2] == '/')) {
      if (!n) return 0;
      while (n && path[--n] != '/');
      path[n] = 0;
      arg += 2;
      continue;
    }
    size = 0;
    if (n + 1 >= PATH_SIZE) return 0;
    path[n++] = '/';
    while (*arg && *arg != '/') {
      if (n + 1 >= PATH_SIZE || ++size >= FS_NAME_SIZE || (unsigned char)*arg < 32 || *arg == '\\' || *arg == ':') return 0;
      path[n++] = *arg++;
    }
    path[n] = 0;
  }
  return 1;
}

#endif
