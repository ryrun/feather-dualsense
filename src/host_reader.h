#pragma once

namespace host_reader {

void Init();
void Task();

enum class Output { Keyboard, Mouse, Gamepad };
void RetryOutput(Output output);

}  // namespace host_reader

