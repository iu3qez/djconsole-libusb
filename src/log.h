#pragma once

extern int g_verbose;

#define LOG(...) do { if (g_verbose) printf(__VA_ARGS__); } while (0)
