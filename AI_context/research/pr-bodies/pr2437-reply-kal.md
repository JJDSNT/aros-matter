Thanks, Kal. I followed the references through and you're right: every pointer object and every screen holds its own reference, and InstallPointer()/ResetPointer() move the screens and empty monitors before the old pointer is dropped. The monitor's missing reference appears to be redundant under the intended ownership contract, and this PR doesn't establish the root cause.

What stands: on amiga-m68k the memory the monitor points to has been freed and reused (with mungwall, pointer->sprite reads 0x1ADEBCA1), and with this change the boots stopped failing in the conditions I tested. That only shows the symptom was suppressed, not where the corruption comes from.

I've moved this to draft and am tracing the SharedPointer lifecycle on the original code (creation, every obtain/release, every MM_SetPointerShape) to find the first invalid operation. I'll update here with what it shows, or close this if the cause is elsewhere.
