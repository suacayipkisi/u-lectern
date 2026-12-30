# Fenced code blocks

```c
#include <stdio.h>

/* A comment */
int main(int argc, char **argv)
{
  for (int i = 0; i < argc; i++)
    printf("%d: %s\n", i, argv[i]);
  return 0;
}
```

```python
def greet(name: str) -> str:
    """Docstring."""
    return f"Hello, {name}!"  # comment
```

```rust
fn main() {
    let v: Vec<i32> = (1..=3).collect();
    println!("{:?}", v);
}
```

```js
const add = (a, b) => a + b; // arrow
console.log(`sum: ${add(1, 2)}`);
```

```json
{ "name": "t-code", "version": [0, 5], "ok": true, "none": null }
```

```diff
- removed line
+ added line
  unchanged
```

~~~sh
# tilde fence
echo "$HOME" | tr a-z A-Z
~~~

```
no language given
	a tab-indented line
```

````md
```
a fence inside a longer fence
```
````
