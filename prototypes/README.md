# Prototypes

Throwaway programs that answer one question. Start one with `./studio new NAME "Question?"`
and run it with `./studio run NAME`.

- One question each, written in the prototype's `README.md` with its start date.
- No tests, plan or documentation entry is required.
- Not built by default and not built by CI. The target is `prototype_NAME`.
- It may be broken. A prototype is built against the current libraries, so it can stop compiling
  when they change. That is fine: fix it if you still need it, or delete it.
- When the question is answered, promote the code to a tool or the game, or delete the directory.
  Nothing is removed automatically.
- Production code, tools and tests never include or link a prototype.
- `template.c` is the starting point for `./studio new`.
