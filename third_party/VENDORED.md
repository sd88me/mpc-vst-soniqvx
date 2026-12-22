Musashi (MIT, Karl Stenerud), github.com/kstenerud/Musashi at 313ebf1bd9f4d0d93341eb5ce21fd8a119e9dbdd, without test/ and example/.
Local change: a per-thread pointer selects the CPU state (M68K_TLS, defined in src/engine/m68kconf_sd1.h), so several plugins can run at once;
m68k_set_context() points at the caller's state instead of copying it. Only pointers and a few ints are thread-local: MPC has little room for static TLS.
