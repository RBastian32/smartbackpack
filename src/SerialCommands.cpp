#include "SerialCommands.hpp"

SerialCommand decode_command(char key){
    switch(key){
        case 'n': return SerialCommand::NextPage;
        case 'a': return SerialCommand::Arm;
        case 'd': return SerialCommand::Disarm;
        case 'p': return SerialCommand::ReadPulse;
        default: return SerialCommand::None;

    }
}