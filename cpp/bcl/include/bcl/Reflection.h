// System.Reflection.Assembly: only ever passed to ResourceManager, which ignores it.
#pragma once
#include "cs/Lang.h"

namespace System::Reflection {

class Assembly : public virtual ::cs::Object
{
public:
    Assembly() {}
};

}  // namespace System::Reflection
