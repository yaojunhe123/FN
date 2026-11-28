# 2x2 Factorial Interval Tightening & ExactRat Bit-Growth Report (T=64)

| Mode | Steps | Width X | Width Y | Status |
| :--- | :---: | :---: | :---: | :--- |
| `OpPrecomp=OFF,InvTighten=OFF` | 64 | `8.26858e-10` | `8.26858e-10` | `Valid` |
| `OpPrecomp=ON,InvTighten=OFF` | 64 | `4.27176e-17` | `4.26091e-17` | `Valid` |
| `OpPrecomp=OFF,InvTighten=ON` | 64 | `8.26858e-10` | `8.26858e-10` | `Valid` |
| `OpPrecomp=ON,InvTighten=ON` | 64 | `4.27176e-17` | `4.26091e-17` | `Valid` |

## ExactRat `(3/2)^T` Four-Metric Bit Growth
- `T=100`: alu=200, bit_ops=16128, output_bits=260, peak_bytes=36
- `T=400`: alu=800, bit_ops=219456, output_bits=1035, peak_bytes=132
