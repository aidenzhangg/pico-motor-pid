# Verilog encoder decoder

`quadrature_decoder.v` does in hardware what `firmware/encoder.c` does in software:
it adds or subtracts 1 on every edge of A or B. It passes both signals through two
flip-flops first, because they aren't in step with the clock.

The testbench checks itself. It uses made-up A/B signals, not recordings from the
motor. With [Icarus Verilog](https://steveicarus.github.io/iverilog/):

```
iverilog -g2012 -Wall -o quadrature_decoder_tb hdl/quadrature_decoder.v hdl/quadrature_decoder_tb.v
vvp quadrature_decoder_tb
```

It also writes `quadrature_decoder.vcd`, which you can open in GTKWave.
