#pragma once



enum class SerialCommand{
    None,
    NextPage,
    Arm,
    Disarm,
    ReadPulse
};

SerialCommand decode_command(char key);
