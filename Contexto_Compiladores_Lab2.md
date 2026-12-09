# Contexto académico — Compiladores I, Lab 2 de MiniLang

UNITEC · CCC501 · Q4 2026 · Ing. Iván de Jesús Deras Tábora

Documento de contexto para una IA que trabajará sobre el repositorio `Lab2-MiniLang-AST-Semantics-Interpreter`. Resume los contenidos de clase relevantes y los relaciona con las interfaces del laboratorio. No es una especificación nueva: ante diferencias, prevalecen `Lab2.md`, la gramática, los encabezados y las pruebas originales.

## 1. Enfoque utilizado en clase

- C++20, parser de descenso recursivo, AST de nodos tipados y operaciones externas sobre el árbol.
- En el laboratorio anterior el parser era un reconocedor: consumía tokens y verificaba la gramática. Ahora cada producción devuelve un nodo del AST.
- Pipeline: código fuente → Lexer → tokens → Parser → AST → análisis semántico → intérprete. El intérprete ejecuta el AST validado, sin generar código destino.
- El análisis semántico comprueba tipos y ámbitos; el intérprete aplica la semántica operacional, es decir, evalúa expresiones y cambia el estado del programa.
- Se estudiaron métodos virtuales y Visitor (tradicional y genérico). Son formas alternativas de recorrer un AST; no es necesario agregar otro Visitor al proyecto entregado.
- Usar código sencillo y coherente con los ejemplos del profesor. Priorizar `if`, `while`, `for`, `switch`, `std::unique_ptr`, `std::unordered_map`, `std::vector`, `std::optional`, `std::variant` y las funciones existentes. Evitar frameworks o abstracciones adicionales.

## 2. AST y parser

Fuente: `03-AST.notes (2).pdf`, diapositivas 4–21 y 24–29.

### 2.1 Representación del árbol

El AST conserva nombres, valores, operadores, estructura y ubicación en el código. Omite puntuación, paréntesis, comas y producciones auxiliares. Los paréntesis sí afectan el agrupamiento. Los nodos son datos inmutables y las operaciones viven fuera de ellos.

| Clase base | Nodos concretos y campos principales |
|---|---|
| `Expr` | `IntLiteral(value)`, `BoolLiteral(value)`, `IdentExpr(name)`, `UnaryExpr(op, operand)`, `BinaryExpr(op, left, right)`, `CallExpr(callee, args)` |
| `Stmt` | `VarDecl(type, name, init)`, `Assign(name, value)`, `Print(expr)`, `Read(name)`, `CallStmt(call)`, `Block(stmts)`, `If(cond, thenBlock, elseBranch)`, `While(cond, body)`, `For(init, cond, update, body)`, `Return(value)` |
| `Decl` | `FunctionDecl(returnType, name, params, body)`, `Param(type, name)` |
| `Program` | `items` en orden de aparición |

`Node` es la base; `kind()` identifica el nodo concreto mediante `NodeKind`, `loc()` contiene `SourceLocation` (línea y columna). `Expr`, `Stmt` y `Decl` son categorías base. Las enumeraciones vistas son `TypeKind` (`Int`, `Bool`, `Void`), `UnaryOp` (`Neg`, `Not`) y `BinaryOp` (`Add`, `Sub`, `Mul`, `Div`, `Lt`, `Le`, `Gt`, `Ge`, `Eq`, `Ne`, `And`, `Or`).

Se usa `std::unique_ptr` para que cada nodo sea dueño de sus hijos, `std::make_unique` para crearlos y `std::move` para transferir propiedad al padre. Los hijos opcionales son punteros nulos. No se copian nodos ni se administran con `new/delete` manuales. `ExprPtr` y `StmtPtr` son los aliases de punteros propietarios.

La asignación es una sentencia, no una expresión. `else if` no tiene nodo propio: es un `If` anidado en `elseBranch`. Un `If` tiene condición, bloque `then` obligatorio y rama `else` opcional (`Block`, `If` o `nullptr`). Un `For` tiene cuatro campos; `init`, `cond` y `update` pueden faltar, el cuerpo es obligatorio.

### 2.2 Descenso recursivo y construcción

El parser usa el token actual `tok_`, `next()` para avanzar, `accept()` para consumir un token opcional si coincide y `expect()` para exigir uno (error sintáctico si no coincide). Consultar las firmas de `Parser.hpp`.

La precedencia de menor a mayor en el proyecto es `||`, `&&`, igualdad, comparación, suma/resta, multiplicación/división, unarios y primarios. Las reglas se llaman entre sí según esa jerarquía.

Ejemplo: `x = (y + x) * 3;`

```text
Assign x
  Binary *
    Binary +
      Ident y
      Ident x
    Int 3
```

### 2.3 A1: additive (ejemplo de clase, diapositivas 18–19)

Gramática: `additive → term (("+" | "-") term)*`.

El ejemplo de clase sigue este patrón (adaptar a las firmas reales):

```cpp
SourceLocation loc = tok_.loc;
ExprPtr lhs = term();
while (tok_.kind == Tok::Plus || tok_.kind == Tok::Minus) {
    BinaryOp op = tok_.kind == Tok::Plus ? BinaryOp::Add : BinaryOp::Sub;
    next();
    ExprPtr rhs = term();
    lhs = std::make_unique<BinaryExpr>(loc, op, std::move(lhs), std::move(rhs));
}
return lhs;
```

Cada iteración usa el árbol acumulado como hijo izquierdo. Así `8 - 3 - 1` equivale a `(8 - 3) - 1` y no a `8 - (3 - 1)`. `term()` conserva la prioridad de `*` y `/`. Si no hay suma ni resta, devolver el nodo original. Guardar la ubicación del primer token **antes** de consumir el primer término. No usar la ubicación del operador ni alterar la ubicación de los literales.

### 2.4 A2: ifStmt (ejemplo de clase, diapositiva 21)

Gramática: `ifStmt → "if" "(" expr ")" block ("else" (ifStmt | block))?`.

El patrón visto es guardar `expect(Tok::KwIf, "'if'").loc`, exigir `(`, analizar `expr()`, exigir `)`, analizar `block()`, y dejar `StmtPtr elseBranch` inicialmente nulo. Si `accept(Tok::KwElse)` tiene éxito, analizar recursivamente `ifStmt()` si el siguiente token es `KwIf`; si no, analizar `block()`. Construir `If` con los tres hijos mediante `std::move`.

No permitir cuerpos sin llaves ni crear un bloque vacío artificial cuando no existe `else`.

### 2.5 Operaciones sobre el AST

En clase se vieron dos alternativas: un método virtual por operación en los nodos, y una clase Visitor que separa las operaciones de los datos.

- `Visitor<R>::visit(const Node&)` despacha mediante `kind()` y llama al `visitX` del nodo concreto. El helper `as<T>()` hace una conversión estática; debe conocerse el tipo antes de usarlo. No es una conversión comprobada por sí sola.
- `AstPrinter`: resultado `void`. `NodeCounter`: resultado `int` (un nodo más el conteo de sus hijos). `TypeChecker`: devuelve `Type`. `Interpreter`: devuelve `Value` al evaluar expresiones.
- También se vio el Visitor tradicional con `accept(Visitor&)` y métodos `visit` que retornan `void`. En ese diseño el TypeChecker guarda el resultado en `result_`. No mezclar esta interfaz con el Visitor genérico.
- **En el repositorio:** `Visitor.hpp` ilustra la alternativa genérica; `Semantic::expression`, `Semantic::statement`, `Interpreter::eval` e `Interpreter::execute` ya despachan con `kind()` y `static_cast`. Conservar ese diseño, sin agregar `accept`, `result_`, clases o un nuevo TypeChecker.

## 3. Análisis semántico

Fuente: `04-Analisis_Semantico (1).pdf`, diapositivas 7–15, 18–23, 29–33.

La gramática no garantiza que un programa tenga sentido. `int x = true;` puede tener AST correcto y aun así fallar por tipos. El analizador trabaja antes de ejecutar. Los tipos suben desde los hijos al padre (atributo sintetizado); el ámbito y el tipo de retorno esperado son contexto heredado.

### 3.1 Tipos y reglas

| Regla | Comportamiento |
|---|---|
| S01 | Un nombre debe estar declarado antes de su uso. |
| S02 | No redeclarar en el mismo ámbito. |
| S03–S04 | Inicialización y asignación con el tipo exacto de la variable. |
| S05 | `+ - * /`: int e int → int. |
| S06 | `< <= > >=`: int e int → bool. |
| S07 | `== !=`: ambos operandos del mismo tipo de valor → bool. |
| S08 | `&& \|\|`: bool y bool → bool. |
| S09 | `-` unario: int → int; `!`: bool → bool. |
| S10 | Condiciones de if/while/for de tipo bool. |
| S11 | `read` requiere variable int. |
| S12–S15 | Llamadas: símbolo invocable, aridad, tipos y uso del resultado. |
| S16–S18 | Retorno compatible, valor obligatorio cuando corresponde y return dentro de una función. |
| S19 | Nombre de función duplicado. |
| S20 | Retorno en todos los caminos; visto en clase, **fuera del alcance de Lab 2**. |

Solo existen valores `int` y `bool`. `void` solo es tipo de retorno de función. No hay coerciones implícitas: `1 == true`, `!5` e `if (3)` son inválidos.

### 3.2 Tabla de símbolos y B1

La tabla de símbolos almacena **metadatos, no valores**: nombre, tipo, clase de símbolo y firma de función. El ejemplo de clase usa una pila de tablas:

```cpp
using Scope = std::unordered_map<std::string, Symbol>;
std::vector<Scope> scopes_;
```

El primer ámbito es global; el último es actual (`back()`). Entrar a un ámbito agrega una tabla; salir la elimina. `declare` inserta solo en el último ámbito y detecta duplicados. `lookup` busca del más interno al global con `find`, y devuelve un puntero al símbolo encontrado o `nullptr`. La clase mostró `std::views::reverse`; iteradores inversos (`rbegin/rend`) también permiten la misma búsqueda sin agregar otra dependencia.

`it->second` es el valor del par del mapa (el `Symbol`), y `&it->second` es su dirección. El nombre es la llave. No usar `operator[]` al buscar porque podría insertar un símbolo inexistente.

```text
int x = 1;
{ int x = 2; print x; }
print x;
```

El ocultamiento (shadowing) es válido: se imprime 2 y después 1. Una segunda declaración de `x` en el mismo ámbito es error.

El inicializador se analiza antes de registrar su variable. La firma de una función se registra antes de analizar el cuerpo, permitiendo recursión directa; no hay declaraciones adelantadas. En Lab 2 parámetros y cuerpo comparten ámbito; solo bloques anidados crean uno nuevo. El encabezado del `for` tiene ámbito propio que desaparece al terminar el ciclo.

**Adaptación al proyecto:** en clase `SymbolTable::declare` devolvía bool, pero aquí `Semantic::declare` devuelve void y recibe `SourceLocation` y `const char* duplicate`. Si el nombre ya existe, reportar `semanticError(loc, duplicate, mensaje)` (S02 o S19). `Semantic::lookup` no reporta errores; quien lo usa emite S01 donde corresponda. `Symbol` tiene `TypeKind type` y `const FunctionDecl* function` (nulo para variables; no nulo para funciones). La firma se obtiene de `function->params` y `function->returnType` o del tipo guardado.

### 3.3 B2: condiciones

`Semantic::expression(e)` sintetiza el tipo de una expresión. `Semantic::condition(const Expr& e)` debe usarla y requerir `TypeKind::Bool`. Si no coincide, S10 en `e.loc()`. No evaluar el valor de la condición. No comprobar solo si el nodo es un literal booleano: `x > 3` también tiene tipo bool.

### 3.4 B3: llamadas

`Semantic::call(const CallExpr& c, bool valueRequired)`:

1. Resolver `c.callee` con `lookup`; si no existe, S01 en `c.loc()`.
2. Si existe pero no es función (`Symbol::function` nulo), S12 en `c.loc()`.
3. Comparar cantidad de argumentos (`c.args.size()`) con cantidad de parámetros de la declaración; S13 en `c.loc()`.
4. Obtener el tipo de cada argumento mediante `expression(*c.args[i])`, en orden, y compararlo con `params[i]->type`; S14 en la ubicación del argumento incompatible.
5. Si se requiere un valor y el retorno es `Void`, S15 en `c.loc()`.
6. Devolver el tipo de retorno de la función. Una llamada como sentencia puede descartar el resultado.

### 3.5 B4: retorno

`returnType_` es `std::optional<TypeKind>` que indica si se analiza una función y el retorno declarado. `Return::value` es un hijo opcional.

- Sin función activa: S18 en `r.loc()`.
- `return;` permitido solo en funciones void; en función no void, S17.
- Retorno con valor en función void o de tipo incompatible: S16.
- En una función no void, el valor debe tener el tipo exacto, obtenido con `expression(*r.value)`.

Las ubicaciones de todos estos errores son las del `return`. No implementar análisis de todos los caminos S20.

## 4. Interpretación

Fuente: `05-Interpretacion (1).pdf`, diapositivas 4–19 y 21–22.

Interpretar es recorrer el AST y ejecutarlo. Una expresión devuelve un valor; una sentencia produce un efecto. A diferencia del analizador, aquí se guardan valores concretos. No volver a analizar sintaxis ni a verificar tipos en el intérprete: el AST ya está validado. Los errores dinámicos siguen siendo posibles.

### 4.1 Valores y entornos

```cpp
using Value = std::variant<std::int32_t, bool>;
```

`std::get<bool>(v)` o `std::get<std::int32_t>(v)` extrae el valor del tipo correspondiente. `void` no es un valor. `std::optional<Value>` expresa que puede no existir valor de retorno.

En clase se propuso `Environment` con puntero al padre y `unordered_map` de valores; define inserta en el ámbito actual, lookup busca hasta el global y assign cambia el primer nombre encontrado.

En el laboratorio la interfaz ya existente es:

```cpp
struct Environment {
    Environment* parent;
    std::unordered_map<std::string, Value> locals;
    Value* find(const std::string&);
    void assign(const std::string&, Value, SourceLocation);
};
```

`find` ya implementa la búsqueda desde el entorno actual hacia sus padres y devuelve un puntero mutable o nullptr. `eval(const Expr&, Environment&)` calcula valores y `execute(const Stmt&, Environment&)` ejecuta sentencias. No crear nuevas tablas ni agregar funciones redundantes.

### 4.2 C1: asignación

Reutilizar `find(name)`, modificar el valor apuntado si existe y no insertar una variable nueva. Si no existe en un AST validado, es un error interno (`std::logic_error`, siguiendo el estilo existente), no una nueva declaración ni un error de tipos. Un ámbito interno puede actualizar una variable de un padre si no tiene una variable local con ese nombre.

### 4.3 C2: cortocircuito (diapositiva 11)

En clase el Visitor evalúa el operando izquierdo y solo visita el derecho si es necesario. El laboratorio usa `eval(*b.left, env)` y `eval(*b.right, env)` en lugar de `visit`.

- `&&`: si el izquierdo es false, devolver false inmediatamente.
- `||`: si el izquierdo es true, devolver true inmediatamente.
- En los demás casos, evaluar una vez el derecho y devolver su valor booleano.

Ejemplo: `false && (10 / 0 > 1)` devuelve false sin dividir entre cero. `true || (10 / 0 > 1)` devuelve true. No calcular ambos operandos antes de decidir. La verificación semántica sí analiza los tipos de ambos operandos aunque uno vaya a omitirse al ejecutar.

### 4.4 Sentencias y control

`VarDecl` evalúa el inicializador o usa 0/false; `Assign` evalúa su expresión y cambia el valor; `Print` escribe un valor por línea; `Read` lee un entero decimal; `CallStmt` descarta el retorno si existe. `Block` ejecuta sentencias en un entorno hijo. `If` elige una rama. `While` comprueba la condición antes de cada vuelta. `For`: inicio → condición → cuerpo → actualización → condición; el encabezado tiene su entorno y el cuerpo un hijo por iteración.

### 4.5 C3: señal de retorno (diapositivas 16–17)

En clase se compararon excepciones, bandera mutable y señal de control. Se eligió una señal explícita, pues `return` es flujo normal, no un error. En el repositorio:

```cpp
enum class Flow { Normal, Return };
struct ExecResult {
    Flow flow = Flow::Normal;
    std::optional<Value> value;
};
```

`blockContents(const Block& b, Environment& env)` recorre `b.stmts`, llama a `execute(*stmt, env)` para cada una y devuelve inmediatamente el `ExecResult` completo si `flow == Flow::Return`. Al finalizar sin retorno, devuelve `Flow::Normal` sin valor. No crear otro entorno aquí: el llamador ya gestiona el ámbito. No comprobar solo `value.has_value()`: `return;` también debe interrumpir la ejecución aunque no tenga valor.

Los bloques y ciclos propagan la señal; la llamada a la función la consume. Un `for` que recibe Return del cuerpo no debe ejecutar la actualización. El código base ya implementa el manejo de ciclos.

### 4.6 Llamadas y errores dinámicos

Los argumentos se evalúan de izquierda a derecha en el entorno del llamador; cada llamada crea un marco nuevo cuyo padre es global, no el marco del llamador. Se copian los valores a los parámetros y se ejecuta el cuerpo. El ámbito es léxico y la recursión usa marcos independientes. Las funciones se registran al llegar a su declaración de nivel superior.

R01: división por cero (nodo de división); R02: entrada inválida (read); R03: profundidad de llamada excedida (sitio de llamada, límite por defecto 128). La clase dejaba el desbordamiento sin detectar; el proyecto ya incluye R04 y manejo de caída al final de función no void. No modificar esas partes ni extenderlas como tareas adicionales.

## 5. Contrato específico del laboratorio

Fuente: `Lab2.md`, `README.md`, `src/` y `tests/` del ZIP original.

Es una práctica sin calificación ni entrega. No depende de Lab 1. La evaluación Workspace tendrá otro proyecto y tareas nuevas. El laboratorio proporciona Lexer, AST, driver, gramática, gran parte de Semantic/Interpreter y pruebas públicas.

| Archivo a modificar | Tareas |
|---|---|
| `src/ParserTasks.cpp` | A1 `Parser::additive`, A2 `Parser::ifStmt` |
| `src/SemanticTasks.cpp` | B1 `Semantic::declare`/`lookup`, B2 `condition`, B3 `call`, B4 `checkReturn` |
| `src/InterpreterTasks.cpp` | C1 `Environment::assign`, C2 `Interpreter::logical`, C3 `Interpreter::blockContents` |

Completar los nueve TODO (diez funciones por B1). Mantener firmas, namespace `minilang`, APIs, tipos, gramática y pruebas. No reemplazar el proyecto por uno nuevo ni integrar código del Lab 1.

`semanticError(loc, rule, message)` y `runtimeError(...)` lanzan diagnósticos. Los mensajes nuevos deben ser breves, no vacíos y en inglés. `unfinished` es solo el marcador de tareas pendientes; no debe quedar en las implementaciones finales. Los errores sintácticos los manejan las funciones del parser.

El driver usa stderr para `file:line:column: ID: message`, stdout para AST o programa. Las ubicaciones empiezan en 1. Se detiene tras el primer diagnóstico y no ejecuta si falla el análisis.

| Exit code | Significado |
|---|---|
| 0 | Éxito |
| 1 | Error léxico/sintáctico P01 |
| 2 | Error semántico Sxx |
| 3 | Error de ejecución Rxx |
| 4 | TODO pendiente |
| 64 | Invocación o archivo inválido |

El proyecto admite `--ast`, `--check-only` y ejecución normal. `--check-only` no ejecuta ni lee stdin. No agregar `--tokens` solo porque aparecía como propuesta de clase. No cambiar el límite de literales: magnitud máxima 2147483647, incluso con `-` unario; ceros iniciales válidos.

## 6. Compilación y comprobación

Requisitos: C++20, CMake 3.20+, Python 3. No requiere RE-flex, Graphviz ni librerías externas. Los comandos siguientes usan un directorio de build separado; escoger el generador compatible con el entorno real (por ejemplo MinGW en Windows si está instalado). Si hay un build previo con otro generador, usar uno nuevo.

```sh
cmake -S . -B build-lab2
cmake --build build-lab2
ctest --test-dir build-lab2 -L ast --output-on-failure
ctest --test-dir build-lab2 -L semantic --output-on-failure
ctest --test-dir build-lab2 -R "^runtime_direct_" --output-on-failure
ctest --test-dir build-lab2 -L runtime --output-on-failure
ctest --test-dir build-lab2 -L end-to-end --output-on-failure
ctest --test-dir build-lab2 --output-on-failure
```

Las pruebas de AST directo permiten probar el intérprete sin depender de parser o semántica. Implementar C3 antes de ejecutar fixtures de asignación y retorno. Para generadores multiconfiguración usar `--config Debug` y `ctest -C Debug` si corresponde.

Comprobar las salidas exactas, códigos de salida y ubicaciones de error con `tests/Checks.py`, `tests/AstPositions.cpp`, `tests/RuntimeFixtures.cpp`. No alterar pruebas para que pasen. Ejemplos del repositorio: `trace.min` imprime `14\n4\n`; `input.min` con `input.stdin` imprime `42\n`; `order.min` imprime `2\n6\n2\n`. Los tests deben probarse realmente, no asumir éxito.

## 7. Preferencias para el código y explicación

- Usar el estilo y los helpers del starter. Mantener soluciones directas, comprensibles para un estudiante que vio estos temas en clase.
- Comentarios cortos solo cuando expliquen algo no obvio: búsqueda de ámbitos, transferencia de propiedad, cortocircuito, propagación de return.
- No agregar funcionalidades, dependencias, archivos o documentación al repositorio salvo necesidad real explicada. No hacer cambios cosméticos ni refactors generales.
- Al finalizar, resumir qué se implementó en cada tarea, archivos modificados, pruebas realizadas y resultado real. Explicar brevemente cómo funcionan las funciones, para poder estudiarlas antes de la evaluación.

## Fuentes del contexto

- `03-AST.notes (2).pdf`: AST, propiedad de memoria, parser constructor, Visitor. En particular, diapositivas 18 y 21 contienen los patrones de A1 y A2.
- `04-Analisis_Semantico (1).pdf`: tabla de símbolos, reglas S01–S20, tipos y operaciones. Diapositiva 13: pila de tablas; diapositivas 31–33: Visitor tradicional y contraste con Visitor<R>.
- `05-Interpretacion (1).pdf`: `Value`, `Environment`, cortocircuito y señal de retorno. Diapositivas 11 y 17 contienen patrones para C2 y C3.
- `Lab2.md`, `README.md`, encabezados, implementaciones y pruebas del ZIP original: contratos definitivos de las nueve tareas. Las adaptaciones al starter descritas arriba no son exigencias adicionales de las diapositivas.
