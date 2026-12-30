## Why softmax uses the exponential

For logits $z \in \mathbb{R}^K$ the probability of class $i$ is

$$p_i = \frac{e^{z_i}}{\sum_{j=1}^{K} e^{z_j}}$$

The exponential keeps every $p_i > 0$, and the gradient of the cross-entropy \( L = -\log p_y \) becomes simple:

\[ \frac{\partial L}{\partial z_i} = p_i - \mathbb{1}[i = y] \]

| Input | Output |
|---|---|
| $z = (1, 2)$ | $(0.27, 0.73)$ |
| $z = (0, 0)$ | $(0.5, 0.5)$ |

```c
float softmax(const float *z, int k, int i)
{
  float sum = 0;
  for (int j = 0; j < k; j++)
    sum += expf(z[j]);
  return expf(z[i]) / sum; /* overflows for large z: subtract the maximum first */
}
```

- It costs `$5` or $5 and $6 a month: prices stay text.
- **Temperature** $\tau$ divides the logits: $z_i / \tau$.
