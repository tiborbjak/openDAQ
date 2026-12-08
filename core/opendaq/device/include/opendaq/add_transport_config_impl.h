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
#include <opendaq/add_transport_config_ptr.h>
#include <opendaq/add_transport_config_private.h>
#include <opendaq/component_type_ptr.h>
#include <coreobjects/property_object_impl.h>

BEGIN_NAMESPACE_OPENDAQ

class PUBLIC_EXPORT AddTransportConfigImpl : public GenericPropertyObjectImpl<IPropertyObject, IAddTransportConfig, IAddTransportConfigPrivate>
{
    class Partial
    {
        Partial()
        {
        }
        friend class AddTransportConfigImpl;
    };

public:
    using Super = GenericPropertyObjectImpl<IPropertyObject, IAddTransportConfig, IAddTransportConfigPrivate>;

    explicit AddTransportConfigImpl(const DictPtr<IString, ITransportOption>& transportOptions);
    explicit AddTransportConfigImpl(Partial);

    ErrCode INTERFACE_FUNC getAvailableTransportOptions(IDict** transportOptions) override;
    ErrCode INTERFACE_FUNC setTransportOption(IString* id) override;
    ErrCode INTERFACE_FUNC getTransportOption(ITransportOption** transportOption) override;
    ErrCode INTERFACE_FUNC setPort(Int port) override;
    ErrCode INTERFACE_FUNC getPort(Int* port) override;

    ErrCode INTERFACE_FUNC isPortSet(Bool* isSet) override;

    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;

    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;

    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);
    static AddTransportConfigPtr Create(const DictPtr<IString, ITransportOption>& typeOptions,
                                        const DictPtr<IString, ITransportOption>& capabilityOptions = nullptr);
    static AddTransportConfigPtr Bind(const SerializedObjectPtr& saved,
                                      const DictPtr<IString, ITransportOption>& typeOptions,
                                      const DictPtr<IString, ITransportOption>& capabilityOptions = nullptr);
    static void LoadSelection(const SerializedObjectPtr& saved,
                              const AddTransportConfigPtr& config,
                              const DictPtr<IString, ITransportOption>& typeOptions);

protected:
    ErrCode serializeCustomValues(ISerializer* serializer, bool forUpdate) override;
    ErrCode serializePropertyValue(const StringPtr& name,
                                   const ObjectPtr<IBaseObject>& value,
                                   ISerializer* serializer,
                                   bool forUpdate) override;

private:
    static DictPtr<IString, ITransportOption> listedOptions(const DictPtr<IString, ITransportOption>& typeOptions,
                                                            const DictPtr<IString, ITransportOption>& capabilityOptions);
    static StringPtr resolveSavedSelection(const StringPtr& id,
                                           const DictPtr<IString, ITransportOption>& typeOptions,
                                           const DictPtr<IString, ITransportOption>& transportOptions);

    void freezeTransportOptions();
    void readUnsetPortAsSelectedOptionPort();
};

namespace nested_transport_config
{
inline constexpr const char* TransportConfig = "TransportConfig";

PUBLIC_EXPORT void add(const PropertyObjectPtr& owner,
                       const ComponentTypePtr& type,
                       const DictPtr<IString, ITransportOption>& capabilityOptions,
                       const StringPtr& propertyName = TransportConfig);
PUBLIC_EXPORT ErrCode get(const PropertyObjectPtr& owner,
                          IAddTransportConfig** config,
                          const StringPtr& propertyName = TransportConfig);
PUBLIC_EXPORT ErrCode loadSelection(ISerializedObject* nestingSaved,
                                    const PropertyObjectPtr& owner,
                                    const ComponentTypePtr& type,
                                    const StringPtr& propertyName = TransportConfig);
}

END_NAMESPACE_OPENDAQ
