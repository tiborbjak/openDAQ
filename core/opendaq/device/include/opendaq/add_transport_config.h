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
#include <coreobjects/property_object.h>
#include <coretypes/dictobject.h>
#include <opendaq/transport_option.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [templated(defaultAliasName: AddTransportConfigPtr)]
 * [interfaceSmartPtr(IAddTransportConfig, GenericAddTransportConfigPtr)]
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceSmartPtr(ITransportOption, TransportOptionPtr, "<opendaq/transport_option_ptr.h>")]
 */

/*!
 * @ingroup opendaq_add_device_config
 * @addtogroup opendaq_add_transport_config Add transport config
 * @{
 */

/*!
 * @brief Selects the transport option and the port that a device or a streaming connects over.
 *
 * The `TransportOption` selection holds the ID of the selected option, the first listed option by default.
 * `Port` reads as the port of the selected option until it is written, so it follows the selection.
 * A written port stays when another option is selected, whatever value it was written with.
 * `AvailableTransportOptions` holds one object per listed option, named by its ID.
 * The listed options are read-only and fixed when the config is created.
 * The saved form of a config leaves out the listed options.
 */
DECLARE_OPENDAQ_INTERFACE(IAddTransportConfig, IBaseObject)
{
    // [templateType(transportOptions, IString, ITransportOption)]
    /*!
     * @brief Gets the listed transport options.
     * @param[out] transportOptions The options keyed by ID, in the listed order
     */
    virtual ErrCode INTERFACE_FUNC getAvailableTransportOptions(IDict** transportOptions) = 0;

    /*!
     * @brief Selects a listed transport option.
     * @param id The ID of the option
     * @retval OPENDAQ_ERR_NOTFOUND when no listed option has the ID.
     */
    virtual ErrCode INTERFACE_FUNC setTransportOption(IString* id) = 0;

    /*!
     * @brief Gets the selected transport option.
     * @param[out] transportOption The selected option
     */
    virtual ErrCode INTERFACE_FUNC getTransportOption(ITransportOption** transportOption) = 0;

    /*!
     * @brief Sets the port to connect at, whichever option is selected.
     * @param port The port, or -1 to make the port follow the selected option again
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when the port is neither -1 nor between 0 and 65535.
     */
    virtual ErrCode INTERFACE_FUNC setPort(Int port) = 0;

    /*!
     * @brief Gets the port to connect at.
     * @param[out] port The written port, else the port of the selected option
     */
    virtual ErrCode INTERFACE_FUNC getPort(Int* port) = 0;
};

/*!
 * @brief Creates an add transport config that lists the given transport options.
 * @param transportOptions The options keyed by ID, in the order to list them
 * @retval OPENDAQ_ERR_INVALIDPARAMETER when no option is given, or an option is keyed by other than its ID.
 */
//[factory(Hide)]
OPENDAQ_DECLARE_CLASS_FACTORY(
    LIBRARY_FACTORY, AddTransportConfig,
    IDict*, transportOptions
)

/*!@}*/

END_NAMESPACE_OPENDAQ
