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
 * `TransportOption` is implicit until it is written.
 * Selecting null or clearing `TransportOption` makes it implicit again and selects the first listed option.
 * `Port` can only be written while `TransportOption` is explicit, and `TransportOption` can't be made implicit while `Port` is explicit.
 * `Port` is implicit until it is written: it reads as the port of the selected option, so it follows the selection.
 * A written port is explicit, whatever value it was written with, and stays when another option is selected.
 * Writing -1 or clearing `Port` makes it implicit again.
 * `AvailableTransportOptions` holds one object per listed option, named by its ID.
 * The listed options are read-only.
 * The saved form of a config always holds the selected option and its security mode, and never the listed options.
 * Loading a saved form with an explicit port keeps its option and adds the type's option to the listed ones when they don't list it.
 * Loading a saved form with an implicit port replaces an option that is not listed by the first listed option.
 * A protected option is never replaced, and its load fails.
 * Binding the config to a server capability makes an explicit port equal to the capability's port of the selected option implicit.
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
     * @param id The ID of the option, or null to make the option implicit again
     * @retval OPENDAQ_ERR_NOTFOUND when no listed option has the ID.
     * @retval OPENDAQ_ERR_INVALIDSTATE when the ID is null and the port is explicit.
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
     * @retval OPENDAQ_ERR_INVALIDSTATE when the port is not -1 and the transport option is implicit.
     */
    virtual ErrCode INTERFACE_FUNC setPort(Int port) = 0;

    /*!
     * @brief Gets the port to connect at.
     * @param[out] port The explicit port, else the port of the selected option
     */
    virtual ErrCode INTERFACE_FUNC getPort(Int* port) = 0;
};

/*!@}*/

END_NAMESPACE_OPENDAQ
