# TC-059 Streaming signature callbacks

## Objective

Exercise the production streaming callbacks in `stream.h` through the
test fixture, including recovery when buffer allocation fails.

## Preconditions

Use a Linux x86-64 development build with the OpenSSL headers and libraries
for the selected runtime. Enable the C address and undefined behavior
sanitizers for the second run.

## Procedure

1. Run `scripts/validate.sh --openssl-prefix "$prefix"` and
   `scripts/sanitize.sh --openssl-prefix "$prefix"` for each selected runtime.
2. Check the TC-059 rows from `src/test/stream.c`. The fixture exercises
   uninitialized and empty input, a null pointer with nonzero length,
   overflow, failed growth and failed duplication. The allocation hook
   is local to the test translation unit.
3. Resume the same operation with a fragmented 65,537-byte binary message.
   Check independent copies, short signature output, a modified message,
   a modified signature, reinitialization and release of the original.
4. Repeat reset, update, duplicate and free 100 times for each profile.

## Expected result and evidence

Require nine distinct PASS rows per run, each with the byte and cycle counts.
Keep the runtime, build mode, exit status and sanitizer diagnostics. Any
unexpected acceptance, state loss, leak or sanitizer error fails the case.
