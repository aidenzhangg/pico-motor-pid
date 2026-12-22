#!/usr/bin/env python3
"""Runs firmware/quadrature_encoder.pio in a small emulator.

Only the instructions that program uses are supported. It checks counting in
both directions, that invalid jumps don't count, and that it works from any
starting pin state.
"""

import random
import re
from pathlib import Path

SOURCE = Path(__file__).resolve().parent.parent / "firmware" / "quadrature_encoder.pio"
MASK = 0xFFFFFFFF


def assemble(text):
    code, labels, wrap_target, wrap = [], {}, 0, None
    for line in text.split("% c-sdk")[0].splitlines():
        line = line.split(";")[0].strip()
        if line == ".wrap_target":
            wrap_target = len(code)
        elif line == ".wrap":
            wrap = len(code) - 1
        elif line.endswith(":"):
            labels[line[:-1].removeprefix("public ").strip()] = len(code)
        elif line and not line.startswith("."):
            code.append(re.split(r"[,\s]+", line))
    return code, labels, wrap_target, wrap


class Machine:
    def __init__(self, pins):
        self.code, self.labels, self.wrap_target, self.wrap = assemble(SOURCE.read_text())
        self.pins, self.y, self.isr, self.osr = pins, 0, pins, pins   # as the init code does
        self.pc, self.count = self.labels["update"], 0

    def step(self):
        op, *args = self.code[self.pc]
        nxt = self.wrap_target if self.pc == self.wrap else self.pc + 1
        if op == "jmp" and len(args) == 1:
            nxt = self.labels[args[0]]
        elif op == "jmp" and args[0] == "y--":
            if self.y != 0:
                nxt = self.labels[args[1]]
            self.y = (self.y - 1) & MASK
        elif op == "mov":
            dst, src = args
            value = getattr(self, src.lstrip("~"))
            if src.startswith("~"):
                value = ~value & MASK
            if dst == "pc":
                nxt = value
            else:
                setattr(self, dst, value)
        elif op == "push":
            self.count, self.isr = self.isr, 0
        elif op == "out" and args == ["isr", "2"]:
            self.isr, self.osr = self.osr & 3, self.osr >> 2
        elif op == "in" and args == ["pins", "2"]:
            self.isr = ((self.isr << 2) | self.pins) & MASK
        else:
            raise ValueError(f"unsupported instruction: {op} {args}")
        self.pc = nxt

    def read(self, pins):
        """Set the pins, let the program run, return the signed count."""
        self.pins = pins
        for _ in range(40):
            self.step()
        return self.count - (1 << 32) if self.count >> 31 else self.count


FORWARD = [0b00, 0b01, 0b11, 0b10]   # B*2 + A, A changes first


def main():
    code = assemble(SOURCE.read_text())[0]
    assert len(code) <= 32, "too big for PIO memory"

    for start in range(4):
        m, pos = Machine(FORWARD[start]), 0
        assert m.read(FORWARD[start]) == 0
        random.seed(start)
        for direction in [1] * 50 + [-1] * 120 + [random.choice([-1, 1]) for _ in range(500)]:
            pos += direction
            got = m.read(FORWARD[(start + pos) % 4])
            assert got == pos, f"expected {pos}, got {got}"
        assert m.read(FORWARD[(start + pos + 2) % 4]) == pos, "an invalid jump was counted"

    print(f"PIO program OK ({len(code)} instructions)")


if __name__ == "__main__":
    main()
