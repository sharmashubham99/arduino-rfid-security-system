#pragma once
struct Servo { int pos = -1; void attach(int) {} void write(int p) { pos = p; } };
