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

    static AddTransportConfigPtr bind(const std::string& saved,
                                      const DictPtr<IString, ITransportOption>& typeOptions,
                                      const DictPtr<IString, ITransportOption>& capabilityOptions = nullptr)
    {
        AddTransportConfigPtr config;
        const auto bindSaved = [&](const SerializedObjectPtr& obj)
        {
            config = AddTransportConfigImpl::Bind(obj, typeOptions, capabilityOptions);
        };
        JsonDeserializer().callCustomProc(bindSaved, saved);
        return config;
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

TEST_F(AddTransportConfigTest, CreateListsTypeOptionsFilteredByCapability)
{
    const auto typeOptions = createOptions({{"plain", 7420}, {"ws-tls", 7421}, {"wss", 7414}});
    ASSERT_EQ(AddTransportConfigImpl::Create(typeOptions).getAvailableTransportOptions().getKeyList(),
              List<IString>("plain", "ws-tls", "wss"));

    const auto created = AddTransportConfigImpl::Create(typeOptions, createOptions({{"wss", 8414}, {"other", 9000}, {"plain", 8420}}));

    const auto options = created.getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("plain", "wss"));
    ASSERT_EQ(options.get("wss").getPort(), 8414);
    expectSelection(created, "plain", 8420);
}

TEST_F(AddTransportConfigTest, CreateWithNoOptionLeftReturnsNull)
{
    ASSERT_FALSE(AddTransportConfigImpl::Create(createOptions({{"plain", 7420}}), Dict<IString, ITransportOption>()).assigned());
    ASSERT_FALSE(AddTransportConfigImpl::Create(Dict<IString, ITransportOption>()).assigned());
    ASSERT_FALSE(AddTransportConfigImpl::Create(nullptr).assigned());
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

TEST_F(AddTransportConfigTest, SavedFormHoldsSelectionOnceAndLeavesOutOptionsAndUnsetPort)
{
    const auto countKeys = [](const std::string& saved)
    {
        const std::string key = R"("TransportOption")";
        size_t count = 0;
        for (auto pos = saved.find(key); pos != std::string::npos; pos = saved.find(key, pos + key.size()))
            ++count;
        return count;
    };

    const auto expectSaved = [&](const std::string& id)
    {
        const auto saved = save(config);
        ASSERT_NE(saved.find(fmt::format(R"("TransportOption":"{}")", id)), std::string::npos);
        ASSERT_EQ(countKeys(saved), 1u);
        ASSERT_EQ(saved.find("AvailableTransportOptions"), std::string::npos);
        ASSERT_EQ(saved.find("Port"), std::string::npos);
    };

    expectSaved("plain");

    config.setTransportOption("ws-tls");
    expectSaved("ws-tls");
}

TEST_F(AddTransportConfigTest, ClearRestoresDefaultSelection)
{
    config.setTransportOption("ws-tls");
    config.asPtr<IPropertyObject>().clearPropertyValue("TransportOption");

    expectSelection(config, "plain", 7420);
    ASSERT_NE(save(config).find(R"("TransportOption":"plain")"), std::string::npos);
}

TEST_F(AddTransportConfigTest, SavedFormDoesNotDeserialize)
{
    ASSERT_THROW(JsonDeserializer().deserialize(save(config)), NotFoundException);

    config.setPort(9000);
    ASSERT_THROW(JsonDeserializer().deserialize(save(config)), NotFoundException);
}

TEST_F(AddTransportConfigTest, BindKeepsSelectionAndPort)
{
    config.setTransportOption("ws-tls");
    config.setPort(7501);

    const auto loaded = bind(save(config), createOptions({{"plain", 7500}, {"ws-tls", 7501}}));

    expectSelection(loaded, "ws-tls", 7501);
    expectPortSet(loaded, true);
    ASSERT_EQ(loaded.getAvailableTransportOptions().get("ws-tls").getPort(), 7501);

    loaded.setTransportOption("plain");
    expectSelection(loaded, "plain", 7501);
}

TEST_F(AddTransportConfigTest, BindKeepsDefaultSelectionAndUnsetPort)
{
    const auto loaded = bind(save(config), createOptions({{"ws-tls", 7501}, {"plain", 7500}}));

    expectSelection(loaded, "plain", 7500);
    expectPortSet(loaded, false);
}

TEST_F(AddTransportConfigTest, LoadIntoExistingConfigResetsPortAndLoadsSelection)
{
    const auto typeOptions = config.getAvailableTransportOptions();
    const auto loaded = createConfig(typeOptions);
    loaded.setPort(9000);
    config.setTransportOption("ws-tls");

    const auto update = [&](const SerializedObjectPtr& saved)
    {
        checkErrorInfo(loaded.asPtr<IUpdatable>()->updateInternal(saved, nullptr));
        expectSelection(loaded, "plain", 7420);
        AddTransportConfigImpl::LoadSelection(saved, loaded, typeOptions);
    };
    JsonDeserializer().callCustomProc(update, save(config));

    expectSelection(loaded, "ws-tls", 7421);
    expectPortSet(loaded, false);
}

TEST_F(AddTransportConfigTest, LoadWithoutSavedSelectionKeepsSelectionAndPort)
{
    config.setTransportOption("ws-tls");
    config.setPort(9000);

    const auto typeOptions = config.getAvailableTransportOptions();
    AddTransportConfigImpl::LoadSelection(nullptr, config, typeOptions);
    const auto loadSelection = [&](const SerializedObjectPtr& saved)
    {
        AddTransportConfigImpl::LoadSelection(saved, config, typeOptions);
    };
    JsonDeserializer().callCustomProc(loadSelection, R"({"__type":"AddTransportConfig"})");

    expectSelection(config, "ws-tls", 9000);
    expectPortSet(config, true);
}

TEST_F(AddTransportConfigTest, BindRejectsUnknownSelection)
{
    config.setTransportOption("ws-tls");
    ASSERT_THROW(bind(save(config), createOptions({{"plain", 7420}, {"wss", 7414}})), NotFoundException);
    ASSERT_THROW(bind(save(config), nullptr), NotFoundException);
}

TEST_F(AddTransportConfigTest, BindRejectsProtectedSelectionTheCapabilityDoesNotList)
{
    auto typeOptions = createOptions({{"plain", 7420}});
    typeOptions.set("ws-tls", TransportOptionBuilder("ws-tls").setPort(7421).setSecurityMode(SecurityMode::Encrypted).build());
    const auto secure = createConfig(typeOptions);
    secure.setTransportOption("ws-tls");
    const auto saved = save(secure);

    ASSERT_THROW(bind(saved, typeOptions, createOptions({{"plain", 8420}})), NotFoundException);
    ASSERT_THROW(bind(saved, typeOptions, Dict<IString, ITransportOption>()), NotFoundException);
}

TEST_F(AddTransportConfigTest, BindFallsBackFromUnprotectedSelectionTheCapabilityDoesNotListAndResetsPort)
{
    const auto typeOptions = createOptions({{"plain", 7420}, {"ws-tls", 7421}, {"wss", 7414}});
    config.setPort(9000);
    const auto saved = save(config);

    const auto loaded = bind(saved, typeOptions, createOptions({{"wss", 8414}, {"ws-tls", 8421}}));
    expectSelection(loaded, "ws-tls", 8421);
    expectPortSet(loaded, false);

    ASSERT_FALSE(bind(saved, typeOptions, Dict<IString, ITransportOption>()).assigned());
}

TEST_F(AddTransportConfigTest, BindRejectsAnythingButSavedForm)
{
    ASSERT_THROW(bind(R"({"__type":"PropertyObject"})", config.getAvailableTransportOptions()), InvalidParameterException);
    ASSERT_THROW(bind(serialize(config), config.getAvailableTransportOptions()), InvalidParameterException);
}

END_NAMESPACE_OPENDAQ
