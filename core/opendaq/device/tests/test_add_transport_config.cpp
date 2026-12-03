#include <gtest/gtest.h>
#include <opendaq/add_transport_config_impl.h>
#include <opendaq/add_transport_config_private_ptr.h>
#include <opendaq/transport_option_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>

BEGIN_NAMESPACE_OPENDAQ

class AddTransportConfigTest : public testing::Test
{
protected:
    AddTransportConfigPtr config = createConfig(createOptions({{"plain", 7420}, {"ws-tls", 7421}}));

    static AddTransportConfigPtr createConfig(const DictPtr<IString, ITransportOption>& transportOptions)
    {
        return createWithImplementation<IAddTransportConfig, AddTransportConfigImpl>(transportOptions);
    }

    static DictPtr<IString, ITransportOption> createOptions(const std::vector<std::pair<std::string, Int>>& idsAndPorts)
    {
        auto options = Dict<IString, ITransportOption>();
        for (const auto& [id, port] : idsAndPorts)
            options.set(id, TransportOptionBuilder(id).setPort(port).build());
        return options;
    }

    static void expectSelection(const AddTransportConfigPtr& config, const std::string& id, Int port)
    {
        ASSERT_EQ(config.getTransportOption().getId(), id);
        ASSERT_EQ(config.getPort(), port);
    }

    static void expectPortSet(const AddTransportConfigPtr& config, bool portSet)
    {
        ASSERT_EQ(config.asPtr<IAddTransportConfigPrivate>().isPortSet(), portSet);
    }

    static void expectOptionsFrozen(const AddTransportConfigPtr& config)
    {
        const PropertyObjectPtr container = config.asPtr<IPropertyObject>().getPropertyValue("AvailableTransportOptions");
        ASSERT_THROW(container.addProperty(IntProperty("Other", 0)), FrozenException);
        ASSERT_TRUE(container.getPropertyValue("plain").isFrozen());
    }

    static std::string serialize(const AddTransportConfigPtr& config)
    {
        const auto serializer = JsonSerializer();
        config.asPtr<ISerializable>().serialize(serializer);
        return serializer.getOutput();
    }

    static std::string save(const AddTransportConfigPtr& config)
    {
        const auto serializer = JsonSerializer();
        config.asPtr<IUpdatable>().serializeForUpdate(serializer);
        return serializer.getOutput();
    }

    static void load(const AddTransportConfigPtr& config, const std::string& saved)
    {
        const auto update = [&](const SerializedObjectPtr& obj)
        {
            checkErrorInfo(config.asPtr<IUpdatable>()->updateInternal(obj, nullptr));
        };
        JsonDeserializer().callCustomProc(update, saved);
    }
};

TEST_F(AddTransportConfigTest, Defaults)
{
    const auto options = config.getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("plain", "ws-tls"));
    ASSERT_TRUE(options.isFrozen());
    expectOptionsFrozen(config);
    expectSelection(config, "plain", 7420);
    expectPortSet(config, false);
}

TEST_F(AddTransportConfigTest, PortFollowsSelectedOption)
{
    config.setTransportOption("ws-tls");
    expectSelection(config, "ws-tls", 7421);
    expectPortSet(config, false);

    config.setPort(9000);
    config.setTransportOption("plain");
    expectSelection(config, "plain", 9000);
    expectPortSet(config, true);

    config.setPort(-1);
    expectSelection(config, "plain", 7420);
    expectPortSet(config, false);
}

TEST_F(AddTransportConfigTest, PortWrittenWithItsCurrentValueIsSet)
{
    config.setPort(7420);
    config.setTransportOption("ws-tls");
    expectSelection(config, "ws-tls", 7420);
    expectPortSet(config, true);
}

TEST_F(AddTransportConfigTest, PropertyViewMatchesTypedGetters)
{
    const auto obj = config.asPtr<IPropertyObject>();
    obj.setPropertyValue("Port", 7420);
    obj.setPropertyValue("TransportOption", "ws-tls");
    expectSelection(config, "ws-tls", 7420);
    ASSERT_EQ(obj.getPropertyValue("Port"), 7420);
    expectPortSet(config, true);

    obj.setPropertyValue("Port", -1);
    expectSelection(config, "ws-tls", 7421);
    ASSERT_EQ(obj.getPropertyValue("Port"), 7421);
    expectPortSet(config, false);
}

TEST_F(AddTransportConfigTest, InvalidSelection)
{
    ASSERT_THROW(config.setTransportOption("wss"), NotFoundException);
    expectSelection(config, "plain", 7420);
}

TEST_F(AddTransportConfigTest, InvalidPort)
{
    ASSERT_THROW(config.setPort(65536), InvalidParameterException);
    expectPortSet(config, false);
}

TEST_F(AddTransportConfigTest, InvalidOptions)
{
    ASSERT_THROW(createConfig(Dict<IString, ITransportOption>()), InvalidParameterException);

    auto options = Dict<IString, ITransportOption>();
    options.set("plain", TransportOptionBuilder("ws-tls").build());
    ASSERT_THROW(createConfig(options), InvalidParameterException);
}

TEST_F(AddTransportConfigTest, Clone)
{
    config.setTransportOption("ws-tls");
    config.setPort(9000);

    const AddTransportConfigPtr cloned = config.asPtr<IPropertyObjectInternal>().clone().asPtr<IAddTransportConfig>();

    expectSelection(cloned, "ws-tls", 9000);
    expectPortSet(cloned, true);
    ASSERT_EQ(cloned.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    expectOptionsFrozen(cloned);

    cloned.setPort(-1);
    cloned.setTransportOption("plain");
    expectSelection(cloned, "plain", 7420);
    expectSelection(config, "ws-tls", 9000);
}

TEST_F(AddTransportConfigTest, SerializeRoundTrip)
{
    config.setTransportOption("ws-tls");

    const AddTransportConfigPtr deserialized = JsonDeserializer().deserialize(serialize(config)).asPtr<IAddTransportConfig>();

    expectSelection(deserialized, "ws-tls", 7421);
    expectPortSet(deserialized, false);
    ASSERT_EQ(deserialized.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    expectOptionsFrozen(deserialized);

    deserialized.setTransportOption("plain");
    expectSelection(deserialized, "plain", 7420);
}

TEST_F(AddTransportConfigTest, SavedFormLeavesOutOptionsAndUnsetValues)
{
    ASSERT_EQ(save(config).find("TransportOption"), std::string::npos);

    config.setTransportOption("ws-tls");
    const auto saved = save(config);
    ASSERT_EQ(saved.find("AvailableTransportOptions"), std::string::npos);
    ASSERT_NE(saved.find(R"("TransportOption":"ws-tls")"), std::string::npos);
    ASSERT_EQ(saved.find("Port"), std::string::npos);
}

TEST_F(AddTransportConfigTest, LoadKeepsSelectionAndPort)
{
    config.setTransportOption("ws-tls");
    config.setPort(7501);

    const auto loaded = createConfig(createOptions({{"plain", 7500}, {"ws-tls", 7501}}));
    load(loaded, save(config));

    expectSelection(loaded, "ws-tls", 7501);
    expectPortSet(loaded, true);
    ASSERT_EQ(loaded.getAvailableTransportOptions().get("ws-tls").getPort(), 7501);

    loaded.setTransportOption("plain");
    expectSelection(loaded, "plain", 7501);
}

TEST_F(AddTransportConfigTest, LoadRejectsUnknownSelection)
{
    config.setTransportOption("ws-tls");

    const auto loaded = createConfig(createOptions({{"plain", 7420}, {"wss", 7414}}));
    ASSERT_THROW(load(loaded, save(config)), NotFoundException);
}

END_NAMESPACE_OPENDAQ
