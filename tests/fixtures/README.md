# Fixtures

## `pi-rpc.jsonl`

What Pi 1.12.0 wrote to its standard output in RPC mode, line for line, so that `core/pi.blood` and `core/chat.blood`
are tested against Pi's real records rather than against what its documents say.

It was recorded on Linux on December 26, 2026 with `pi --mode rpc --no-tools --no-session`, against a small local
server that spoke the OpenAI chat API and streamed a made-up answer, so that no model or key was involved. The commands
sent, in order, with their ids:

1. `models`: `get_available_models`
2. `model`: `set_model` to the made-up model
3. `orlok-1`: `prompt` "hi", answered in full
4. `orlok-2`: `prompt` "slow one", streamed slowly
5. `busy`: `prompt` while that answer was on its way, which Pi refuses
6. `orlok-3`: `abort`, which keeps what arrived
7. `orlok-4`: `prompt` "fail please", which the server answered with a 401
8. `orlok-5`: `new_session`
9. a line that is not JSON, which Pi answers without an id

One change was made by hand: the answer to `get_available_models` listed 209 models that Pi found on that machine, and
only the first two and the made-up one were kept. The made-up answer holds a U+2028, which is text and not the end of a
line.

`core/pi_lines_tests.blood` copies some of these lines, because `core` cannot read files. `platform/pi_record_tests.blood`
reads the whole file.
