#pragma once

#include "tools/enum-converter.h"

enum class RecognizerKind { PocketSphinx, Phonetic };

class RecognizerKindConverter : public EnumConverter<RecognizerKind> {
public:
    static RecognizerKindConverter& get();

protected:
    std::string getTypeName() override;
    member_data getMemberData() override;
};

std::ostream& operator<<(std::ostream& stream, RecognizerKind value);

std::istream& operator>>(std::istream& stream, RecognizerKind& value);
