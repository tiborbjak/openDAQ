#include <opendaq/add_transport_config_impl.h>
#include <opendaq/container_utils.h>
#include <opendaq/transport_option_impl.h>
#include <coreobjects/eval_value_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_factory.h>
#include <algorithm>

BEGIN_NAMESPACE_OPENDAQ

namespace add_transport_config
{
static const char* TransportOption = "TransportOption";
static const char* Port = "Port";
static const char* SecurityModeKey = "SecurityMode";
static const char* PropValuesKey = "propValues";

static constexpr Int UnsetPort = -1;
static constexpr Int MaxPort = 65535;
static constexpr const char* PortNeedsOption = "The port can only be set while the transport option is set";
}

AddTransportConfigImpl::AddTransportConfigImpl(const DictPtr<IString, ITransportOption>& transportOptions)
    : AddTransportConfigImpl(Partial())
{
    if (!transportOptions.assigned() || transportOptions.getCount() == 0)
        DAQ_THROW_EXCEPTION(InvalidParameterException, "An add transport config needs at least one transport option");

    checkKeyedByIds<ITransportOption>(transportOptions);

    const auto container = nested_transport_options::create(transportOptions);
    const auto ids = EvalValue(fmt::format("%{}:PropertyNames", nested_transport_options::AvailableTransportOptions));
    const StringPtr defaultId = transportOptions.getKeyList().getItemAt(0);

    Super::addProperty(StringPropertyBuilder(add_transport_config::TransportOption, defaultId).setSelectionValues(ids).build());
    Super::addProperty(IntPropertyBuilder(add_transport_config::Port, add_transport_config::UnsetPort)
                           .setMinValue(add_transport_config::UnsetPort)
                           .setMaxValue(add_transport_config::MaxPort)
                           .build());
    Super::addProperty(ObjectPropertyBuilder(nested_transport_options::AvailableTransportOptions, container).setReadOnly(true).build());
    freezeTransportOptions();
    readUnsetPortAsSelectedOptionPort();
    trackExplicitSelection();
}

AddTransportConfigImpl::AddTransportConfigImpl(Partial)
    : Super()
{
}

ErrCode AddTransportConfigImpl::getAvailableTransportOptions(IDict** transportOptions)
{
    OPENDAQ_PARAM_NOT_NULL(transportOptions);

    return daqTry([&]
    {
        auto options = nested_transport_options::get(objPtr);
        options.freeze();
        *transportOptions = options.detach();
    });
}

ErrCode AddTransportConfigImpl::setTransportOption(IString* id)
{
    if (id == nullptr)
        return Super::clearPropertyValue(String(add_transport_config::TransportOption));

    return Super::setPropertyValue(String(add_transport_config::TransportOption), id);
}

ErrCode AddTransportConfigImpl::getTransportOption(ITransportOption** transportOption)
{
    OPENDAQ_PARAM_NOT_NULL(transportOption);

    return daqTry([&]
    {
        const PropertyObjectPtr container = objPtr.getPropertyValue(nested_transport_options::AvailableTransportOptions);
        const StringPtr id = objPtr.getPropertyValue(add_transport_config::TransportOption);
        *transportOption = container.getPropertyValue(id).asPtr<ITransportOption>().detach();
    });
}

ErrCode AddTransportConfigImpl::setPort(Int port)
{
    if (port == add_transport_config::UnsetPort)
        return Super::clearPropertyValue(String(add_transport_config::Port));

    if (port < 0 || port > add_transport_config::MaxPort)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPARAMETER,
                                   fmt::format("Port {} is neither -1 nor between 0 and {}", port, add_transport_config::MaxPort));

    return Super::setPropertyValue(String(add_transport_config::Port), Integer(port));
}

ErrCode AddTransportConfigImpl::getPort(Int* port)
{
    OPENDAQ_PARAM_NOT_NULL(port);

    return daqTry([&] { *port = objPtr.getPropertyValue(add_transport_config::Port); });
}

ErrCode AddTransportConfigImpl::isPortSet(Bool* isSet)
{
    OPENDAQ_PARAM_NOT_NULL(isSet);

    auto lock = getRecursiveConfigLock2();
    *isSet = portSet();
    return OPENDAQ_SUCCESS;
}

ErrCode AddTransportConfigImpl::isTransportOptionSet(Bool* isSet)
{
    OPENDAQ_PARAM_NOT_NULL(isSet);

    auto lock = getRecursiveConfigLock2();
    *isSet = transportOptionSet;
    return OPENDAQ_SUCCESS;
}

ErrCode AddTransportConfigImpl::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    return daqTry([&]
    {
        auto lock = getRecursiveConfigLock2();
        auto obj = createWithImplementation<IPropertyObject, AddTransportConfigImpl>(Partial());
        const auto impl = dynamic_cast<AddTransportConfigImpl*>(obj.getObject());
        impl->configureClonedMembers(getCloneParameters());
        impl->transportOptionSet = transportOptionSet;
        impl->freezeTransportOptions();
        *cloned = obj.detach();
    });
}

// The base saves only stored values, and a cleared selection is not stored.
// A core hook that saves a property's default value would keep the selection in the property values.
ErrCode AddTransportConfigImpl::serializeCustomValues(ISerializer* serializer, bool forUpdate)
{
    OPENDAQ_RETURN_IF_FAILED(Super::serializeCustomValues(serializer, forUpdate));
    if (!forUpdate)
        return OPENDAQ_SUCCESS;

    return daqTry([&]
    {
        const auto option = objPtr.asPtr<IAddTransportConfig>(true).getTransportOption();
        const auto serializerPtr = SerializerPtr::Borrow(serializer);
        serializerPtr.key(add_transport_config::TransportOption);
        serializerPtr.writeString(option.getId());
        serializerPtr.key(add_transport_config::SecurityModeKey);
        serializerPtr.writeInt(static_cast<Int>(option.getSecurityMode()));
    });
}

ErrCode AddTransportConfigImpl::serializePropertyValue(const StringPtr& name,
                                                       const ObjectPtr<IBaseObject>& value,
                                                       ISerializer* serializer,
                                                       bool forUpdate)
{
    if (forUpdate && (name == nested_transport_options::AvailableTransportOptions || name == add_transport_config::TransportOption))
        return OPENDAQ_SUCCESS;

    return Super::serializePropertyValue(name, value, serializer, forUpdate);
}

ErrCode AddTransportConfigImpl::updateInternal(ISerializedObject* obj, IBaseObject* /*context*/)
{
    OPENDAQ_PARAM_NOT_NULL(obj);

    Bool frozen;
    OPENDAQ_RETURN_IF_FAILED(isFrozen(&frozen));
    if (frozen)
        return OPENDAQ_IGNORED;

    auto lock = getRecursiveConfigLock2();
    OPENDAQ_RETURN_IF_FAILED(Super::clearPropertyValue(String(add_transport_config::Port)));
    OPENDAQ_RETURN_IF_FAILED(Super::clearPropertyValue(String(add_transport_config::TransportOption)));
    return OPENDAQ_SUCCESS;
}

ErrCode AddTransportConfigImpl::getSerializeId(ConstCharPtr* id) const
{
    OPENDAQ_PARAM_NOT_NULL(id);

    *id = SerializeId();
    return OPENDAQ_SUCCESS;
}

ConstCharPtr AddTransportConfigImpl::SerializeId()
{
    return "AddTransportConfig";
}

ErrCode AddTransportConfigImpl::Deserialize(ISerializedObject* serialized,
                                            IBaseObject* context,
                                            IFunction* factoryCallback,
                                            IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(serialized);
    OPENDAQ_PARAM_NOT_NULL(obj);

    return daqTry([&]
    {
        const auto createConfig = [](const SerializedObjectPtr&, const BaseObjectPtr&, const StringPtr&)
        {
            return createWithImplementation<IAddTransportConfig, AddTransportConfigImpl>(Partial());
        };

        auto config = Super::DeserializePropertyObject(serialized, context, factoryCallback, createConfig);
        const auto impl = dynamic_cast<AddTransportConfigImpl*>(config.getObject());
        impl->freezeTransportOptions();
        impl->readUnsetPortAsSelectedOptionPort();
        impl->trackExplicitSelection();
        impl->transportOptionSet = impl->portSet();
        *obj = config.detach();
    });
}

AddTransportConfigPtr AddTransportConfigImpl::Create(const DictPtr<IString, ITransportOption>& typeOptions,
                                                     const DictPtr<IString, ITransportOption>& capabilityOptions)
{
    const auto options = listedOptions(typeOptions, capabilityOptions);
    return (options.getCount() > 0) ? createWithImplementation<IAddTransportConfig, AddTransportConfigImpl>(options) : nullptr;
}

AddTransportConfigPtr AddTransportConfigImpl::Bind(const SerializedObjectPtr& saved,
                                                   const DictPtr<IString, ITransportOption>& typeOptions,
                                                   const DictPtr<IString, ITransportOption>& capabilityOptions)
{
    if (!saved.hasKey("__type") || saved.readString("__type") != SerializeId())
        DAQ_THROW_EXCEPTION(InvalidParameterException, "The saved form is not an add transport config");
    if (!saved.hasKey(add_transport_config::TransportOption))
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Only a saved form can be bound, not a full serialized one");

    auto config = Create(typeOptions, capabilityOptions);
    LoadSelection(saved, config, typeOptions);
    return config;
}

void AddTransportConfigImpl::LoadSelection(const SerializedObjectPtr& saved,
                                           const AddTransportConfigPtr& config,
                                           const DictPtr<IString, ITransportOption>& typeOptions)
{
    if (!saved.assigned() || !saved.hasKey(add_transport_config::TransportOption))
        return;

    const StringPtr savedId = saved.readString(add_transport_config::TransportOption);
    const auto savedSecurityMode = saved.hasKey(add_transport_config::SecurityModeKey)
                                       ? static_cast<SecurityMode>(saved.readInt(add_transport_config::SecurityModeKey))
                                       : SecurityMode::None;
    const bool savedPortSet = saved.hasKey(add_transport_config::PropValuesKey) &&
                              saved.readSerializedObject(add_transport_config::PropValuesKey).hasKey(add_transport_config::Port);
    const auto options = config.assigned() ? config.getAvailableTransportOptions() : Dict<IString, ITransportOption>();
    const auto id = resolveSavedSelection(savedId, savedSecurityMode, savedPortSet, typeOptions, options);
    if (!config.assigned())
        return;

    if (!options.hasKey(id))
    {
        auto withSaved = Dict<IString, ITransportOption>();
        for (const auto& [typeId, typeOption] : typeOptions)
        {
            if (options.hasKey(typeId))
                withSaved.set(typeId, options.get(typeId));
            else if (typeId == id)
                withSaved.set(typeId, typeOption);
        }

        config.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue(nested_transport_options::AvailableTransportOptions,
                                                                           nested_transport_options::create(withSaved));
        dynamic_cast<AddTransportConfigImpl*>(config.getObject())->freezeTransportOptions();
    }

    config.setTransportOption(id);
    if (savedPortSet)
        config.setPort(saved.readSerializedObject(add_transport_config::PropValuesKey).readInt(add_transport_config::Port));
}

void AddTransportConfigImpl::FollowCapabilityPort(const AddTransportConfigPtr& config,
                                                  const DictPtr<IString, ITransportOption>& capabilityOptions)
{
    if (!config.assigned() || !capabilityOptions.assigned())
        return;

    Bool portSet;
    checkErrorInfo(config.asPtr<IAddTransportConfigPrivate>()->isPortSet(&portSet));
    if (!portSet)
        return;

    const StringPtr id = config.getTransportOption().getId();
    if (capabilityOptions.hasKey(id) && capabilityOptions.get(id).getPort() == config.getPort())
        config.setPort(add_transport_config::UnsetPort);
}

DictPtr<IString, ITransportOption> AddTransportConfigImpl::listedOptions(const DictPtr<IString, ITransportOption>& typeOptions,
                                                                         const DictPtr<IString, ITransportOption>& capabilityOptions)
{
    if (!typeOptions.assigned())
        return Dict<IString, ITransportOption>();

    auto options = Dict<IString, ITransportOption>();
    if (capabilityOptions.assigned())
        for (const auto& id : typeOptions.getKeyList())
            if (capabilityOptions.hasKey(id))
                options.set(id, capabilityOptions.get(id));

    return (options.getCount() > 0) ? options : typeOptions;
}

StringPtr AddTransportConfigImpl::resolveSavedSelection(const StringPtr& id,
                                                        SecurityMode savedSecurityMode,
                                                        bool portSet,
                                                        const DictPtr<IString, ITransportOption>& typeOptions,
                                                        const DictPtr<IString, ITransportOption>& transportOptions)
{
    if (transportOptions.hasKey(id))
        return id;

    if (portSet)
    {
        if (!typeOptions.assigned() || !typeOptions.hasKey(id))
            DAQ_THROW_EXCEPTION(NotFoundException, R"(Transport option "{}" is unknown)", id);
        return id;
    }

    const auto securityMode = (typeOptions.assigned() && typeOptions.hasKey(id))
                                  ? std::max(savedSecurityMode, typeOptions.get(id).getSecurityMode())
                                  : savedSecurityMode;
    if (securityMode != SecurityMode::None)
        DAQ_THROW_EXCEPTION(NotFoundException, R"(Cannot resolve secure transport option "{}", which is not available)", id);

    return (transportOptions.getCount() > 0) ? transportOptions.getKeyList().getItemAt(0) : nullptr;
}

bool AddTransportConfigImpl::portSet()
{
    const auto& values = getCloneParameters().propValues;
    const auto it = values.find(add_transport_config::Port);
    return it != values.end() && it->second != add_transport_config::UnsetPort;
}

void AddTransportConfigImpl::freezeTransportOptions()
{
    objPtr.getPropertyValue(nested_transport_options::AvailableTransportOptions).freeze();
}

void AddTransportConfigImpl::readUnsetPortAsSelectedOptionPort()
{
    objPtr.getOnPropertyValueRead(add_transport_config::Port) += [](const PropertyObjectPtr& sender, const PropertyValueEventArgsPtr& args)
    {
        if (args.getValue() == add_transport_config::UnsetPort)
            args.setValue(sender.asPtr<IAddTransportConfig>().getTransportOption().getPort());
    };
}

void AddTransportConfigImpl::trackExplicitSelection()
{
    const auto trackOptionWrite = [](const PropertyObjectPtr& sender, const PropertyValueEventArgsPtr& args)
    {
        const auto impl = dynamic_cast<AddTransportConfigImpl*>(sender.getObject());
        const bool set = (args.getPropertyEventType() == PropertyEventType::Update);
        if (!set && impl->portSet())
        {
            DAQ_THROW_EXCEPTION(InvalidStateException, add_transport_config::PortNeedsOption);
        }
        impl->transportOptionSet = set;
    };
    const auto checkPortWrite = [](const PropertyObjectPtr& sender, const PropertyValueEventArgsPtr& args)
    {
        const auto impl = dynamic_cast<AddTransportConfigImpl*>(sender.getObject());
        const bool set = (args.getPropertyEventType() == PropertyEventType::Update) && (args.getValue() != add_transport_config::UnsetPort);
        if (set && !impl->transportOptionSet)
        {
            DAQ_THROW_EXCEPTION(InvalidStateException, add_transport_config::PortNeedsOption);
        }
    };
    objPtr.getOnPropertyValueWrite(add_transport_config::TransportOption) += trackOptionWrite;
    objPtr.getOnPropertyValueWrite(add_transport_config::Port) += checkPortWrite;
}

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(AddTransportConfigImpl)

namespace nested_transport_config
{
void add(const PropertyObjectPtr& owner,
         const ComponentTypePtr& type,
         const DictPtr<IString, ITransportOption>& capabilityOptions,
         const StringPtr& propertyName)
{
    if (const auto config = AddTransportConfigImpl::Create(type.getAvailableTransportOptions(), capabilityOptions); config.assigned())
        owner.addProperty(ObjectProperty(propertyName, config));
}

ErrCode get(const PropertyObjectPtr& owner, IAddTransportConfig** config, const StringPtr& propertyName)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    return daqTry([&]
    {
        *config = owner.hasProperty(propertyName) ? owner.getPropertyValue(propertyName).asPtr<IAddTransportConfig>().detach() : nullptr;
    });
}

ErrCode loadSelection(ISerializedObject* nestingSaved,
                      const PropertyObjectPtr& owner,
                      const ComponentTypePtr& type,
                      const StringPtr& propertyName)
{
    OPENDAQ_PARAM_NOT_NULL(nestingSaved);

    return daqTry([&]
    {
        const auto nestingSavedPtr = SerializedObjectPtr::Borrow(nestingSaved);
        SerializedObjectPtr saved;
        if (nestingSavedPtr.hasKey(add_transport_config::PropValuesKey))
        {
            const auto values = nestingSavedPtr.readSerializedObject(add_transport_config::PropValuesKey);
            if (values.hasKey(propertyName))
                saved = values.readSerializedObject(propertyName);
        }

        AddTransportConfigPtr config;
        checkErrorInfo(get(owner, &config, propertyName));
        AddTransportConfigImpl::LoadSelection(saved, config, type.getAvailableTransportOptions());
    });
}

void followCapabilityPort(const PropertyObjectPtr& owner,
                          const DictPtr<IString, ITransportOption>& capabilityOptions,
                          const StringPtr& propertyName)
{
    AddTransportConfigPtr config;
    checkErrorInfo(get(owner, &config, propertyName));
    AddTransportConfigImpl::FollowCapabilityPort(config, capabilityOptions);
}

void selectFromConnectionString(const PropertyObjectPtr& owner,
                                const StringPtr& typeId,
                                const utils::ConnectionStringFields& fields,
                                const StringPtr& propertyName)
{
    const auto port = fields.isSmart() ? std::nullopt : fields.port;
    AddTransportConfigPtr config;
    checkErrorInfo(get(owner, &config, propertyName));
    if (!config.assigned() && !fields.transportOption.empty())
    {
        DAQ_THROW_EXCEPTION(NotFoundException, R"(The type "{}" has no transport options)", typeId);
    }

    StringPtr option;
    if (!fields.transportOption.empty())
        option = String(fields.transportOption);
    // TODO: this blocks anything but plain from being the default transport option
    else if (config.assigned() && port.has_value())
        option = config.getAvailableTransportOptions().getKeyList().getItemAt(0);

    if (option.assigned())
    {
        config.setTransportOption(option);
        config.setPort(-1);
        if (port.has_value())
            config.setPort(port.value());
    }
}
}

END_NAMESPACE_OPENDAQ
