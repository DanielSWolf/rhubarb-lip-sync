#include "recognizer-kind.h"

using std::string;

RecognizerKindConverter& RecognizerKindConverter::get() {
    static RecognizerKindConverter converter;
    return converter;
}

string RecognizerKindConverter::getTypeName() {
    return "RecognizerKind";
}

EnumConverter<RecognizerKind>::member_data RecognizerKindConverter::getMemberData() {
    return member_data{
        {RecognizerKind::PocketSphinx, "pocketSphinx"}, {RecognizerKind::Phonetic, "phonetic"}
    };
}

std::ostream& operator<<(std::ostream& stream, RecognizerKind value) {
    return RecognizerKindConverter::get().write(stream, value);
}

std::istream& operator>>(std::istream& stream, RecognizerKind& value) {
    return RecognizerKindConverter::get().read(stream, value);
}
