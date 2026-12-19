# CLAUDE.md

Project memory lives in `.claude/memory/`. Start with [.claude/memory/index.md](.claude/memory/index.md).

## Memory Workflow

1. At the start of a task, read `.claude/memory/index.md` and only the memory files relevant to the request before broad source inspection.
2. Verify implementation details against the current source code and configuration (they remain authoritative over memory).
3. After meaningful codebase changes (modules, interfaces, dependencies, build/test procedures, limitations, or conventions), update only the affected files under `.claude/memory/` and update `index.md` if navigation changes.
4. Keep every Markdown file in `.claude/memory/` (and this linker) at **200 lines or fewer**. Split files rather than letting them grow past 200 lines.
5. Verify internal links and line counts before finishing memory updates.
