# Lab 2: MiniLang AST, Semantic Analysis, and Interpretation

Unit 3–5 practice for Compiladores I (CCC501). **No grade and no submission.**
Start with `Lab2.md` for the walkthrough and contracts. This project does not
use your Lab 1 code. You need a C++20 compiler, CMake 3.20+, and Python 3 for
the public checks. No generator or third-party C++ library is required.

From this folder, in a POSIX shell:

```sh
build=$(mktemp -d)
cmake -S . -B "$build"
cmake --build "$build"
ctest --test-dir "$build" --output-on-failure
```

The starter builds. Checks that reach unfinished tasks fail with `TODO` on
purpose. After edits, rebuild and run a smaller group:

```sh
cmake --build "$build"
ctest --test-dir "$build" -L ast --output-on-failure
ctest --test-dir "$build" -L semantic --output-on-failure
ctest --test-dir "$build" -R '^runtime_direct_' --output-on-failure
ctest --test-dir "$build" -L runtime --output-on-failure
ctest --test-dir "$build" -L end-to-end --output-on-failure
```

Try the three driver modes. The last two reach pending tasks in the starter.

```sh
"$build/minilang" --ast examples/trace.min
"$build/minilang" --check-only examples/trace.min
"$build/minilang" examples/input.min < examples/input.stdin
```

Edit `src/ParserTasks.cpp`, `src/SemanticTasks.cpp`, and
`src/InterpreterTasks.cpp`. `tests/RuntimeFixtures.cpp` constructs ASTs directly
so you can work on interpretation without finishing the parser or analyzer.
