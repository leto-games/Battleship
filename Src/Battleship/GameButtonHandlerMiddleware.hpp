/*
 * GameButtonHandlerMiddleware.hpp
 *
 *  Created on: Jan 13, 2025
 *      Author: Timur
 */

#ifndef INC_BATTLESHIP_GAME_BUTTON_HANDLER_MIDDLEWARE_HPP_
#define INC_BATTLESHIP_GAME_BUTTON_HANDLER_MIDDLEWARE_HPP_

#include <LetoABI/AppEvent.h>
#include <Input/IsEventFunc.hpp>
#include <UI/ButtonHoldHandler.hpp>
#include <UI/ButtonMultiPressHandler.hpp>

// Локальная копия перехватчика из LetoUI (GameSupport/GameButtonHandlerMiddleware):
// в LetoUI его реализация закомментирована (9b6d01c), поэтому пока держим здесь.
namespace GameButtonHandlerMiddleware
{
        inline void HandleEvent(const AppEvent& event, IsEventFunc is_event, ButtonHoldHandler& handler)
        {
                if (is_event(event, true))
                        handler.Press();
                else if (is_event(event, false))
                        handler.Release();
        }

        inline void HandleEvent(const AppEvent& event, IsEventFunc is_event, ButtonMultiPressHandler& handler, int button)
        {
                if (is_event(event, true))
                        handler.Press(button);
                else if (is_event(event, false))
                        handler.Release(button);
        }
}

#endif
