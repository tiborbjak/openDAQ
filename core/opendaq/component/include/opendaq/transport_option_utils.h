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

#include <opendaq/transport_option_ptr.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_ptr.h>
#include <coretypes/dictptr.h>
#include <coretypes/exceptions.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief Checks that a dictionary holds transport options, each keyed by its own id.
 * @param dict The dictionary to check
 * @throws InvalidTypeException if a key is not a string or a value is not a transport option.
 * @throws InvalidParameterException if a key is not the id of its option.
 */
inline void checkTransportOptionsKeyedByIds(IDict* dict)
{
    for (const auto& [key, item] : DictPtr<IBaseObject, IBaseObject>::Borrow(dict))
    {
        const auto id = key.asPtrOrNull<IString, StringPtr>();
        const auto option = item.asPtrOrNull<ITransportOption, TransportOptionPtr>();
        if (!id.assigned() || !option.assigned())
            DAQ_THROW_EXCEPTION(InvalidTypeException, "The dictionary holds an entry that is not a transport option keyed by a string");

        if (id != option.getId())
            DAQ_THROW_EXCEPTION(InvalidParameterException, R"(The transport option "{}" is keyed by "{}")", option.getId(), id);
    }
}

/*!
 * @brief Adds a transport option to a property object as an object property named by its id.
 * @param container The property object that holds the options
 * @param option The option to add
 */
inline void addTransportOptionObject(const PropertyObjectPtr& container, const TransportOptionPtr& option)
{
    container.addProperty(ObjectProperty(option.getId(), option.asPtr<IPropertyObject>()));
}

/*!
 * @brief Gets the transport options a property object holds, keyed by their ids, in property order.
 * @param container The property object that holds the options
 */
inline DictPtr<IString, ITransportOption> getTransportOptionObjects(const PropertyObjectPtr& container)
{
    auto options = Dict<IString, ITransportOption>();
    for (const auto& prop : container.getAllProperties())
    {
        const auto option = container.getPropertyValue(prop.getName()).asPtrOrNull<ITransportOption, TransportOptionPtr>();
        if (option.assigned())
            options.set(option.getId(), option);
    }

    return options;
}

END_NAMESPACE_OPENDAQ
