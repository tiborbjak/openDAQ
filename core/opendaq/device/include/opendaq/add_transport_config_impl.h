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
#include <opendaq/utils/connection_string_fields.h>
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
    ErrCode INTERFACE_FUNC isTransportOptionSet(Bool* isSet) override;

    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;

    ErrCode INTERFACE_FUNC updateInternal(ISerializedObject* obj, IBaseObject* context) override;

    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;

    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);
    static AddTransportConfigPtr Create(const DictPtr<IString, ITransportOption>& typeOptions,
                                        const DictPtr<IString, ITransportOption>& capabilityOptions = nullptr);
    /*!
     * @brief Creates a config for the given options and loads the selection of a saved form into it.
     * @param saved The saved form
     * @param typeOptions The transport options of the type, keyed by ID
     * @param capabilityOptions The transport options of the server capability that matches the type, keyed by ID
     * @throws InvalidParameterException when `saved` is not the saved form of an add transport config.
     * @throws NotFoundException when the saved option can neither be kept nor resolved.
     *
     * The config lists the type's options that the capability lists, in the type's order and with the capability's ports.
     * It lists all of the type's options when the capability options are null, empty or list none of them.
     * The result is null only when the type has no options.
     *
     * The saved form holds the ID and the security mode of the selected option.
     * It holds the port only when it is explicit.
     *
     * The selection is loaded by `LoadSelection`.
     * The port is not compared with the capability's; `FollowCapabilityPort` does that on the config before it is saved.
     */
    static AddTransportConfigPtr Bind(const SerializedObjectPtr& saved,
                                      const DictPtr<IString, ITransportOption>& typeOptions,
                                      const DictPtr<IString, ITransportOption>& capabilityOptions = nullptr);
    /*!
     * @brief Loads the selection of a saved form into a config.
     * @param saved The saved form, or null to keep the selection
     * @param config The config, or null when the type has no options
     * @param typeOptions The transport options of the type, keyed by ID
     * @throws NotFoundException when the saved option can neither be kept nor resolved.
     *
     * With an explicit port, the saved option is kept with the port, whatever its security mode.
     * It is added to the listed options in the type's order when they don't list it.
     * A type that doesn't know the option throws NotFoundException.
     * With an implicit port, a listed option is kept and an option that is not listed is resolved.
     *
     * Resolving goes by the higher of the saved security mode and the type's mode of the option.
     * A saved form without a security mode counts as None.
     * None selects the first listed option, with the port implicit.
     * Any other mode throws NotFoundException.
     * Without type options nothing is listed, so a None option gives a null config.
     *
     * The saved option is loaded before the saved port.
     * `updateInternal` only resets the selection, to an implicit option and port.
     */
    static void LoadSelection(const SerializedObjectPtr& saved,
                              const AddTransportConfigPtr& config,
                              const DictPtr<IString, ITransportOption>& typeOptions);
    /*!
     * @brief Makes an explicit port implicit when it equals the capability's port of the selected option.
     * @param config The config, or null when the type has no options
     * @param capabilityOptions The transport options of the server capability that matches the type, keyed by ID
     *
     * The port is never compared with the type's port.
     */
    static void FollowCapabilityPort(const AddTransportConfigPtr& config, const DictPtr<IString, ITransportOption>& capabilityOptions);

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
                                           SecurityMode savedSecurityMode,
                                           bool portSet,
                                           const DictPtr<IString, ITransportOption>& typeOptions,
                                           const DictPtr<IString, ITransportOption>& transportOptions);

    bool portSet();
    void freezeTransportOptions();
    void readUnsetPortAsSelectedOptionPort();
    void trackExplicitSelection();

    bool transportOptionSet = false;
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
PUBLIC_EXPORT void followCapabilityPort(const PropertyObjectPtr& owner,
                                        const DictPtr<IString, ITransportOption>& capabilityOptions,
                                        const StringPtr& propertyName = TransportConfig);
PUBLIC_EXPORT void selectFromConnectionString(const PropertyObjectPtr& owner,
                                              const StringPtr& typeId,
                                              const utils::ConnectionStringFields& fields,
                                              const StringPtr& propertyName = TransportConfig);
}

END_NAMESPACE_OPENDAQ
