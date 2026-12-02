/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <coretypes/dictptr.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief Gets the first value of a dictionary in iteration order.
 * @param dict The dictionary; may be unassigned.
 * @returns The value, or unassigned if the dictionary is empty or unassigned.
 */
template <typename T, typename KeyT, typename ValueT, typename KeyPtr, typename ValuePtr>
ValuePtr firstValue(const DictObjectPtr<T, KeyT, ValueT, KeyPtr, ValuePtr>& dict)
{
    if (dict.assigned())
    {
        for (const auto& [key, value] : dict)
            return value;
    }

    return ValuePtr();
}

END_NAMESPACE_OPENDAQ
