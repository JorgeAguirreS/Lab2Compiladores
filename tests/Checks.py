"""Validate exit code, stdout and stderr separately for one CTest case."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

EXAMPLES = Path(__file__).resolve().parent.parent / 'examples'
CASES = {}


def add(label, names):
    for name, case in names.items():
        CASES[name] = label, case


# Each CLI case is (source text or relative Path, flags, exit, stdout, diagnostic, stdin fixture).
AST = ('--ast',)
CHECK = ('--check-only',)
add('ast', {
    'ast_parentheses': ('x = (y + x) * 3;', AST, 0,
                        'Program\n  Assign x\n    Binary *\n      Binary +\n        Ident y\n        Ident x\n      Int 3\n'),
    'ast_left_fold': ('print 8 - 3 - 1;', AST, 0,
                       'Program\n  Print\n    Binary -\n      Binary -\n        Int 8\n        Int 3\n      Int 1\n'),
    'ast_syntax_only': ('int x = true;', AST, 0, 'Program\n  VarDecl int x\n    Bool true\n'),
    'ast_optional': ('if (true) {} else if (false) {}', AST, 0,
                      'Program\n  If\n    Bool true\n    Block\n    If\n      Bool false\n      Block\n'),
    'ast_for_optionals': ('for (;;) {}', AST, 0,
                           'Program\n  For\n    <none>\n    <none>\n    <none>\n    Block\n'),
    'syntax_chained_assign': ('x = y = 3;', AST, 1, '', (1, 7, 'P01', "expected ';'")),
    'syntax_expected_operand': ('\n print ;', AST, 1, '', (2, 8, 'P01', 'expected an expression')),
    'syntax_range': ('print 2147483648;', AST, 1, '', (1, 7, 'P01', 'too large')),
    'syntax_minimum_literal': ('print -2147483648;', AST, 1, '', (1, 8, 'P01', 'too large')),
    'syntax_leading_zeros': ('print 000000000000000000002147483647;', AST, 0, 'Program\n  Print\n    Int 2147483647\n'),
    'syntax_braces': ('if (true) print 1;', AST, 1, '', (1, 11, 'P01', '')),
})
add('semantic', {
    'semantic_shadow_recursion': ('int x; { bool x; print x; }\nfunc int again(int n) { return again(n); }', CHECK, 0, ''),
    'semantic_undeclared': ('print notYet; int notYet;', CHECK, 2, '', (1, 7, 'S01', 'undeclared')),
    'semantic_duplicate_param': ('func void f(int p) { int p; }', CHECK, 2, '', (1, 22, 'S02', '')),
    'semantic_type': ('int x = true;', CHECK, 2, '', (1, 1, 'S03', 'initializer')),
    'semantic_assign_type': ('bool v; v = 3;', CHECK, 2, '', (1, 9, 'S04', 'assignment')),
    'semantic_condition': ('while (4) {}', CHECK, 2, '', (1, 8, 'S10', '')),
    'semantic_for_scope': ('for (int i = 0; i < 4; i = 4) {}\nprint i;', CHECK, 2, '', (2, 7, 'S01', 'undeclared')),
    'semantic_arity': ('func int f(int k) { return k; }\nprint f();', CHECK, 2, '', (2, 7, 'S13', '')),
    'semantic_arg_type': ('func int f(int k) { return k; }\nprint f(true);', CHECK, 2, '', (2, 9, 'S14', '')),
    'semantic_void_value': ('func void say() {}\nprint say();', CHECK, 2, '', (2, 7, 'S15', '')),
    'semantic_return_type': ('func bool f() { return 1; }', CHECK, 2, '', (1, 17, 'S16', '')),
    'semantic_return_missing': ('func int f() { return; }', CHECK, 2, '', (1, 16, 'S17', '')),
    'semantic_return_global': ('return 1;', CHECK, 2, '', (1, 1, 'S18', '')),
    'semantic_no_io': (Path('input.min'), CHECK, 0, ''),
    'semantic_failure_gates_runtime': ('print 123; int a = true;', (), 2, '', (1, 12, 'S03', 'initializer')),
})
add('runtime', {
    'runtime_direct_logic': ('logic', 'false\ntrue\nfalse\ntrue\n'),
    'runtime_direct_assign': ('assign', '0\nfalse\n8\n0\ntrue\n'),
    'runtime_direct_flow': ('flow', '17\n'),
    'runtime_div_zero': ('print 7 / 0;', (), 3, '', (1, 7, 'R01', 'division by zero')),
    'runtime_bad_read': (Path('input.min'), (), 3, '', (2, 1, 'R02', 'expected a decimal int'), 'invalid.stdin'),
    'runtime_depth': ('func int recur(int n) { return recur(n); }\nprint recur(0);', ('--max-depth', '5'),
                      3, '', (1, 32, 'R03', 'depth exceeded')),
    'runtime_io': (Path('input.min'), (), 0, '42\n', None, 'input.stdin'),
    'runtime_call_frame': ('int x = 2; func int pick(int k) { k = 8; return x * k; }\n'
                           '{ int x = 9; print pick(x); print x; }', (), 0, '16\n9\n'),
    'runtime_for_return': ('int updates; func int update() { updates = 1; return 0; }\n'
                           'func int work() { for (int i = 0; true; i = update()) { return i; } }\n'
                           'print work(); print updates;', (), 0, '0\n0\n'),
    'runtime_order': ('int x; func int first() { x = 5; return x; }\n'
                      'func int second() { return x; }\nprint first() * second();', (), 0, '25\n'),
})
add('end-to-end', {
    'e2e_check': (Path('order.min'), CHECK, 0, ''),
    'e2e_pipeline': (Path('order.min'), (), 0, '2\n6\n2\n'),
})


def run_case(name, cli, fixtures):
    _, case = CASES[name]
    with tempfile.TemporaryDirectory(prefix='minilang-test-', dir=Path.cwd()) as temporary:
        if name.startswith('runtime_direct_'):
            fixture, expected = case
            command, input_text, rc, diagnostic = [fixtures, fixture], '', 0, None
        else:
            source, flags, rc, expected, *rest = case
            diagnostic = rest[0] if rest else None
            input_text = (EXAMPLES / rest[1]).read_text() if len(rest) > 1 else ''
            if isinstance(source, Path):
                path = EXAMPLES / source
            else:
                path = Path(temporary) / 'case.min'
                path.write_text(source, encoding='utf-8')
            command = [cli, *flags, str(path)]
        if name == 'semantic_no_io':
            # Keep stdin open but never send data/EOF while waiting: reading would block.
            with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE) as child:
                try:
                    child.wait(timeout=3)  # this fixture must never write much output
                except subprocess.TimeoutExpired:
                    child.kill()
                    print('check-only waited for program input or failed to finish', file=sys.stderr)
                    return 1
                result = subprocess.CompletedProcess(command, child.returncode, child.stdout.read(), child.stderr.read())
        else:
            result = subprocess.run(command, input=input_text.encode(), capture_output=True, timeout=3)
        if diagnostic:
            line, col, rule, message = diagnostic
            text = rf'[^\n]*{re.escape(message)}[^\n]*' if message else r'[^\n]+'
            pattern = rf'{re.escape(str(path))}:{line}:{col}: {rule}: {text}\n'
            error_ok = re.fullmatch(pattern.encode(), result.stderr) is not None
        else:
            error_ok = result.stderr == b''
        if result.returncode != rc or result.stdout != expected.encode() or not error_ok:
            print(f'{name}: expected exit {rc}, stdout {expected!r}, diagnostic {diagnostic!r}', file=sys.stderr)
            print(f'actual: exit {result.returncode}, stdout {result.stdout!r}, stderr {result.stderr!r}', file=sys.stderr)
            return 1
    return 0


if __name__ == '__main__':
    if sys.argv[1:] == ['--list']:
        print(';'.join(f'{name}:{label}' for name, (label, _) in CASES.items()))
    else:
        sys.exit(run_case(*sys.argv[1:]))
