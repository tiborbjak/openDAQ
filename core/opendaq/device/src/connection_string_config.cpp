#include <opendaq/connection_string_config.h>
#include <opendaq/add_device_config_legacy.h>
#include <opendaq/add_transport_config_impl.h>
#include <opendaq/authentication_config_ptr.h>
#include <opendaq/streaming_type_utils.h>
#include <coreobjects/property_object_protected_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

namespace connection_string_config
{
static const char* ConnectionString = "ConnectionString";
static const char* TypeConfig = "TypeConfig";
static const char* AuthenticationConfig = "AuthenticationConfig";

static utils::ConnectionStringFields apply(const PropertyObjectPtr& config,
                                           const StringPtr& typeId,
                                           const StringPtr& prefix,
                                           const StringPtr& connectionString)
{
    utils::ConnectionStringFields fields;
    try
    {
        fields = utils::ConnectionStringFields::parse(connectionString.toStdString());
    }
    catch (const std::invalid_argument& e)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "{}", e.what());
    }

    const PropertyObjectPtr typeConfig = config.getPropertyValue(connection_string_config::TypeConfig);
    for (const auto& [key, value] : fields.options)
        if (typeConfig.hasProperty(key))
            typeConfig.setPropertyValue(key, String(value));
    // This hardcodes module specific type config fields. Consider removing it on the auth cleanup, or when fields outside the
    // type config can also be set through options.
    if (config.hasProperty(connection_string_config::AuthenticationConfig))
        applyLegacyCredentials(config.getPropertyValue(connection_string_config::AuthenticationConfig), typeConfig);

    nested_transport_config::selectFromConnectionString(config, typeId, fields);

    if (!fields.isSmart())
        fields.prefix = prefix.toStdString();
    fields.transportOption.clear();
    if (config.hasProperty(nested_transport_config::TransportConfig) || fields.isSmart())
        fields.port.reset();
    fields.options.clear();
    config.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue(connection_string_config::ConnectionString,
                                                                       String(fields.toString()));
    return fields;
}
}

utils::ConnectionStringFields initConnectionString(const PropertyObjectPtr& config,
                                                   const StringPtr& typeId,
                                                   const StringPtr& prefix,
                                                   const StringPtr& connectionString,
                                                   const ListPtr<IServerCapability>& capabilities)
{
    if (!connectionString.assigned() || connectionString.getLength() == 0 || utils::isPrefix(connectionString))
        return utils::ConnectionStringFields();

    const auto fields = connection_string_config::apply(config, typeId, prefix, connectionString);
    nested_transport_config::followCapabilityPort(config, getCapabilityTransportOptions(capabilities, prefix));
    return fields;
}

utils::ConnectionStringFields applyConnectionString(const PropertyObjectPtr& config,
                                                    const StringPtr& typeId,
                                                    const StringPtr& prefix,
                                                    const StringPtr& connectionString)
{
    return connection_string_config::apply(config, typeId, prefix, connectionString);
}

END_NAMESPACE_OPENDAQ
