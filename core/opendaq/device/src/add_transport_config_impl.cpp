#include <opendaq/add_transport_config_impl.h>
#include <opendaq/transport_option_utils.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_factory.h>

BEGIN_NAMESPACE_OPENDAQ

namespace add_transport_config
{
static const char* TransportOption = "TransportOption";
static const char* Port = "Port";
static const char* AvailableTransportOptions = "AvailableTransportOptions";

static constexpr Int UnsetPort = -1;
static constexpr Int MaxPort = 65535;
}

AddTransportConfigImpl::AddTransportConfigImpl(const DictPtr<IString, ITransportOption>& transportOptions)
    : AddTransportConfigImpl(Partial())
{
    if (!transportOptions.assigned() || transportOptions.getCount() == 0)
        DAQ_THROW_EXCEPTION(InvalidParameterException, "An add transport config needs at least one transport option");

    checkTransportOptionsKeyedByIds(transportOptions);

    auto container = PropertyObject();
    auto ids = List<IString>();
    for (const auto& [id, option] : transportOptions)
    {
        addTransportOptionObject(container, option);
        ids.pushBack(id);
    }

    Super::addProperty(StringPropertyBuilder(add_transport_config::TransportOption, ids.getItemAt(0)).setSelectionValues(ids).build());
    Super::addProperty(IntPropertyBuilder(add_transport_config::Port, add_transport_config::UnsetPort)
                           .setMinValue(add_transport_config::UnsetPort)
                           .setMaxValue(add_transport_config::MaxPort)
                           .build());
    Super::addProperty(ObjectPropertyBuilder(add_transport_config::AvailableTransportOptions, container).setReadOnly(true).build());
    freezeTransportOptions();
    readUnsetPortAsSelectedOptionPort();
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
        auto options = getTransportOptionObjects(objPtr.getPropertyValue(add_transport_config::AvailableTransportOptions));
        options.freeze();
        *transportOptions = options.detach();
    });
}

ErrCode AddTransportConfigImpl::setTransportOption(IString* id)
{
    OPENDAQ_PARAM_NOT_NULL(id);

    return Super::setPropertyValue(String(add_transport_config::TransportOption), id);
}

ErrCode AddTransportConfigImpl::getTransportOption(ITransportOption** transportOption)
{
    OPENDAQ_PARAM_NOT_NULL(transportOption);

    return daqTry([&]
    {
        const PropertyObjectPtr container = objPtr.getPropertyValue(add_transport_config::AvailableTransportOptions);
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
    const auto& values = getCloneParameters().propValues;
    const auto it = values.find(add_transport_config::Port);
    *isSet = it != values.end() && it->second != add_transport_config::UnsetPort;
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
        impl->freezeTransportOptions();
        *cloned = obj.detach();
    });
}

ErrCode AddTransportConfigImpl::serializePropertyValue(const StringPtr& name,
                                                       const ObjectPtr<IBaseObject>& value,
                                                       ISerializer* serializer,
                                                       bool forUpdate)
{
    if (forUpdate && name == add_transport_config::AvailableTransportOptions)
        return OPENDAQ_SUCCESS;

    return Super::serializePropertyValue(name, value, serializer, forUpdate);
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
        *obj = config.detach();
    });
}

void AddTransportConfigImpl::freezeTransportOptions()
{
    const PropertyObjectPtr container = objPtr.getPropertyValue(add_transport_config::AvailableTransportOptions);
    for (const auto& prop : container.getAllProperties())
        container.getPropertyValue(prop.getName()).freeze();

    container.freeze();
}

void AddTransportConfigImpl::readUnsetPortAsSelectedOptionPort()
{
    objPtr.getOnPropertyValueRead(add_transport_config::Port) += [](const PropertyObjectPtr& sender, const PropertyValueEventArgsPtr& args)
    {
        if (args.getValue() == add_transport_config::UnsetPort)
            args.setValue(sender.asPtr<IAddTransportConfig>().getTransportOption().getPort());
    };
}

#if !defined(BUILDING_STATIC_LIBRARY)

extern "C" ErrCode PUBLIC_EXPORT createAddTransportConfig(IAddTransportConfig** objTmp, IDict* transportOptions)
{
    return daq::createObject<IAddTransportConfig, AddTransportConfigImpl>(objTmp, transportOptions);
}

#endif

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(AddTransportConfigImpl)

END_NAMESPACE_OPENDAQ
