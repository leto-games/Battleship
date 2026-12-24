#include "GameScene.hpp"

#include "SceneID.hpp"

#include "../Data/GameData.hpp"

#include <LetoFunctions/Draw.hpp>
#include <LetoFunctions/Font.hpp>

using namespace Battleship;

GameScene::GameScene(ISceneManager* game)
	: IScene{ game },
	cursor{10, 10, 7},
	pause_multi_press_handler{ 2, 250 },
	pause_menu{ 2, {64, 25} },
	revanche_answer{ 2, {64, 25} }
	//move{ BattleshipField::PLAYER::PLAYER_X },
	//cursor_animation{ 300 }
{
	pause_menu.InitBaseCatchers();
	revanche_answer.InitBaseCatchers();

	pause_menu.SetStyle(MenuStyle::STYLE_3, leto::font::FindFont(6, LFT_V1_MONO_NORMAL));
	pause_menu.SetHorizonAlignment(MenuHorizonAlignment::CENTER);
	pause_menu.Capture();

	RefreshPauseMenu();

	revanche_answer.SetStyle(MenuStyle::STYLE_3, leto::font::FindFont(6, LFT_V1_MONO_NORMAL));
	revanche_answer.SetHorizonAlignment(MenuHorizonAlignment::CENTER);
	revanche_answer.Capture();

	revanche_answer.AppendMenuItem("ДА", true);
	revanche_answer.AppendMenuItem("НЕТ", false);

	/*

	cursor_animation{ 300 }, cursor{ 2 }
{
	cursor_animation.SetResetToStart(true);
	cursor_animation.Init(&cursor,
		[](Drawable::Circle& cursor, float progress)
		{
			cursor.SetRadius(2 + progress * 5);
		}
	);

	*/

}

void GameScene::OnShow()
{
	Restart();

	Battleship::GameStage.Set(Battleship::my_move ? STAGE_GAME_MY_TURN : STAGE_GAME_OPP_TURN);
}

void GameScene::OnHide()
{
	// Отправить сообщение о разрыве связи
	if (!switch_revanche)
	{
		web_mode = false;
		Battleship::GameStage.Set(STAGE_NONE);
		data_processor.Enable(false);

		//WebMessage msg_out = MakeGameMessage();
		//end_request.MakeRequest(msg_out);
		/// TODO:
		//WebAckOut(msg_out);
	}
	else
	{
		my_field->Clear();
		opp_field->Clear();
	}
}

//#include "ProjectSettings/ProjectSettings.hpp"

void GameScene::Restart()
{
	cursor.SetCell(0, 0);
	// Если не подгрузил инфу из памяти, очищаем все
	if (my_field->ShipsCount() == 0)
		opp_field->Clear();
	winner = 0;
	pause = false;
	pause_menu.ResetCurrentID();

	//fire_request.Cancel();
	//revanche_request.Cancel();
	revanche_answer.ResetCurrentID();

	switch_revanche = false;

	RefreshPauseMenu();
}

//WebMessage Battleship::GameScene::MakeGameMessage() const
//{
//	WebMessage msg_out;
//
//	// Канал для подключения
//	msg_out.channel = opp_channel;
//
//	// Фаза игры
//	msg_out.data[4] = 0x03;
//
//	return msg_out;
//}

void GameScene::RefreshPauseMenu()
{
	pause_menu.Clear();
	pause_menu.ResetCurrentID();

	if (winner != 0)
		pause_menu.AppendMenuItem("РЕВАНШ", PAUSE_STATE::REVANCHE);
	else
		pause_menu.AppendMenuItem("ПРОДОЛЖИТЬ", PAUSE_STATE::CONTINUE);

	pause_menu.AppendMenuItem("ВЫЙТИ", PAUSE_STATE::EXIT);
}

void GameScene::Save()
{
	// Сохранение доступно только для web-режима
	if (!web_mode) return;

	BattleshipSave save{};
	my_field->FillSave(save);
	opp_field->FillSave(save);
	save.crc16_opp_name = leto_api_v1->Globals->CalcCRC16(opp_name.ConstChar(), opp_name.TextLength());

	//GameSave.Set(save);
}

void GameScene::ClearSave()
{
	// Очистка сохранения доступна только для web-режима
	if (!web_mode) return;

	BattleshipSave save{};
	//GameSave.Set(save);
}

void Battleship::GameScene::ShowResult(BattleshipField::AttackResult res)
{
	show_res_timer.Start(1500);
	show_res = res;
}

bool Battleship::GameScene::OppOnline()
{
	uint8_t stage;
	return Battleship::GameStage.Get(stage, Battleship::opp_id);
}

bool Battleship::GameScene::OppReady()
{
	if (!web_mode) 
		return false;

	uint8_t stage;
	if (!Battleship::GameStage.Get(stage, Battleship::opp_id))
		return false;

    return stage == STAGE_GAME_MY_TURN ||
			stage == STAGE_GAME_OPP_TURN ||
			stage == STAGE_FINISH;
}

void Battleship::GameScene::CheckStages()
{
	uint8_t my_stage = GameStage.GetOrDefault();
	uint8_t opp_stage = GameStage.GetOrDefault(opp_id);

	if (winner && !opp_stage)
	{
		scene_manager->SwitchScene(Battleship_Scene::MAIN);
		return;
	}

	my_move = (my_stage == STAGE_GAME_MY_TURN);

	if (my_move)
	{
		uint8_t my_request = Request.GetOrDefault();
		uint8_t response = Response.GetOrDefault(opp_id);
		if (my_request == REQ_ATTACK && response)
		{
			if (response == RESP_ATTACK_POPAL ||
				response == RESP_ATTACK_UBIL || 
				response == RESP_ATTACK_MIMO)
			{
				BattleshipField::AttackResult res = (BattleshipField::AttackResult) (response - 1);
				uint8_t row, col;
				if (CursorRow.Get(row) && CursorCol.Get(col) && row && col)
					opp_field->PutAttackResult(row - 1, col - 1, res);

				Save();
				if (res == BattleshipField::AttackResult::MIMO)
				{
					Request.Set(REQ_YOUR_TURN);
					cursor.SetActive(false);
				}
				else
				{
					ShowResult(res);
					Request.Set(REQ_NONE);
				}

				return;
			}
		}
		else if (my_request == REQ_YOUR_TURN && 
			GameStage.GetOrDefault(opp_id) == STAGE_GAME_MY_TURN)
		{
			Request.Set(REQ_NONE);
			GameStage.Set(STAGE_GAME_OPP_TURN);
			cursor.SetActive(false);
			// Можно в принципе и сюда перенести - GameStage.Set(STAGE_GAME_OPP_TURN);
		}
	}
	else
	{
		cursor.SetActive(false);

		uint8_t request = Request.GetOrDefault(opp_id);
		//uint8_t response = Response.GetOrDefault(opp_id);

		if (!request)
			Response.Set(RESP_NONE);
		else if (request == REQ_ATTACK)
		{
			// Логика выполняется 1 раз
			if (!Response.GetOrDefault())
			{
				// .. Внутренняя логика my_field.Attack
				uint8_t result = 0;
				uint8_t row, col;
				if (CursorRow.Get(row, opp_id) && CursorCol.Get(col, opp_id) && row && col)
					result = static_cast<uint8_t>(my_field->Attack(row - 1, col - 1)) + 1;
				Response.Set(result);
			}
		}
		else if (request == REQ_YOUR_TURN)
		{
			Response.Set(RESP_NONE);
			GameStage.Set(STAGE_GAME_MY_TURN);
		}
	}
}

#include <Battleship/GameButtonHandlerMiddleware.hpp>
#include <Input/SystemInputID.hpp>

bool GameScene::ProcessInput(const AppEvent& event)
{
	//if (cursor_animation.IsPlaying())
//	return;
	//if (revanche_request.IsProcessingRequest())
	//{
	//	if (revanche_answer.ProcessInput(event))
	//		return true;
	//	else if (IsSystemEnterEvent(event))
	//	{
	//		bool answer = revanche_answer.GetCurrentParam();
//
	//		//WebMessage msg_out = MakeGameMessage();
////
	//		//// Сообщение ДА или НЕТ 
	//		//// (на самом деле сообщение НЕТ отработано не будет, поскольку
	//		//// при смене сцены будет вызван OnHide в котором будет отправлено синхро-сообщение
	//		//// с гарантией доставки - а оно может обрабатываться только одно - 
	//		//// нужно будет поправить в будущем)
	//		//// TODO: добавить обработку нескольких гарантируемых сообщений
	//		//revanche_request.MakeResponse(msg_out, answer ? YES_RESPONSE : NO_RESPONSE);
//
	//		/// TODO:
	//		//WebAckOut(msg_out);
//
	//		// ДА
	//		if (answer)
	//		{
	//			switch_revanche = true;
	//			scene_manager->SwitchScene((uint32_t)Battleship_Scene::PLACE_SHIPS);
	//		}
	//		// НЕТ
	//		else
	//		{
	//			scene_manager->SwitchScene((uint8_t)Battleship_Scene::MAIN);
	//		}
	//	}
	//	return true;
	//}

	if (pause)
	{
		if (pause_menu.ProcessInput(event))
			return true;
		else if (IsSystemEnterEvent(event))
		{
			pause = false;
			PAUSE_STATE state = pause_menu.GetCurrentParam();
			if (state == PAUSE_STATE::EXIT)
			{
				scene_manager->SwitchScene((uint8_t)Battleship_Scene::MAIN);
			}
			else if (state == PAUSE_STATE::REVANCHE)
			{
				GameStage.Set(STAGE_REVENGE);
			}
		}
		return true;
	}

	GameButtonHandlerMiddleware::HandleEvent(event, IsSystemLeftEvent, 		pause_multi_press_handler, 0);
	GameButtonHandlerMiddleware::HandleEvent(event, IsSystemRightEvent, 	pause_multi_press_handler, 1);

	GameButtonHandlerMiddleware::HandleEvent(event, IsSystemLeftEvent,		left_hold_handler);
	GameButtonHandlerMiddleware::HandleEvent(event, IsSystemRightEvent, 	right_hold_handler);
	GameButtonHandlerMiddleware::HandleEvent(event, IsSystemUpEvent,		up_hold_handler);
	GameButtonHandlerMiddleware::HandleEvent(event, IsSystemDownEvent,		down_hold_handler);

	// Управление только при отсутствии запроса
	if (Request.GetOrDefault())
		return false;

	if (web_mode && !OppReady())
		return true;

	if (!cursor.IsActive())
		return true;

	// Добавить обработку в cursor
	if (IsSystemUpEvent(event))
		cursor.Up();
	else if (IsSystemDownEvent(event))
		cursor.Down();
	else if (IsSystemLeftEvent(event))
		cursor.Left();
	else if (IsSystemRightEvent(event))
		cursor.Right();
	else if (IsSystemTurnLeftEvent(event))
		cursor.ScrollLeft();
	else if (IsSystemTurnRightEvent(event))
		cursor.ScrollRight();
	else if (IsSystemEnterEvent(event))
	{
		int row, col;
		cursor.GetCell(row, col);

		if (!opp_field->IsUndefinedCell(row, col))
			return true;

		if (!web_mode)
		{
			BattleshipField::AttackResult res = my_field->Attack(row, col);
			opp_field->PutAttackResult(row, col, res);
		}
		else
		{
			// Пока соперник не опустит ответ, не пройдет
			if (Response.GetOrDefault(opp_id)) 
				return false;
			Request.Set(REQ_ATTACK);
			CursorRow.Set(row + 1);
			CursorCol.Set(col + 1);

			LobbyData_Common.SendNow();

			// ходы в Web
			//if (my_move && !fire_request.IsWaitingResponse())
			//{
			//	//WebMessage msg_out = MakeGameMessage();
////
			//	//// Координаты
			//	//msg_out.data[6] = row + 1;
			//	//msg_out.data[7] = col + 1;
////
			//	//fire_request.MakeRequest(msg_out);
//
			//	/// TODO:
			//	//WebAckOut(msg_out);
			//}
		}
	}

	int cur_row, cur_col;
	cursor.GetCell(cur_row, cur_col);
	opp_field->SetCursorPos(cur_row, cur_col);
	return false;
}

#include "../Bitmaps/BitmapsWithEffects.hpp"
#include <Data/StaticText.hpp>
#include <DrawFunctions/DrawLine.hpp>
#include <DrawFunctions/DrawRectangle.hpp>
#include <DrawFunctions/DrawBitmap.hpp>

static void DrawLines(IScreen& screen, Point2_i lu, Point2_i rd, int step)
{
	using namespace DrawFunctions;

	for (int i = lu.y; i < rd.y; i += step)
	{
		DrawLine(screen, { lu.x, i }, { rd.x, i }, BlackColor);
	}
}

static void DrawWaitLines(IScreen& screen)
{
	DrawLines(screen, {0, 2}, {128, 64}, 2);
}

static void DrawTextCenter(IScreen& screen, int y, StaticTextView text)
{
        const LetoFont_V1* font = leto::font::FindFont(7, LFT_V1_MONO_NORMAL);

        leto::graphics::DrawString(IScreen::ToHandle(&screen), {64 - int(leto::graphics::GetTextWidth(text, font, {1,1}) / 2), y}, text, font);
}

#include <Battleship/Bitmaps/Bitmaps.hpp>
#include <Graphics/ShiftScreen.hpp>

void GameScene::Draw(IScreen& _screen)
{
	ShiftScreen screen(&_screen, _screen.Width() > 128 ? Point2_i{16, 16} : Point2_i{0, 0});
	const LetoFont_V1* font = leto::font::FindFont(7, LFT_V1_MONO_NORMAL);

	using namespace DrawFunctions;

	static StaticText32 text;

	my_field->Draw(screen, {1, 1});
	opp_field->Draw(screen, {65, 1});

	//if (revanche_request.IsProcessingRequest())
	//{
	//	DrawWaitLines(screen);
//
	//	text = "РЕВАНШ?";
	//	DrawTextCenter(screen, 8, text);
	//	//DrawString(screen, {64 - TextWidth(text) / 2, 8}, text);
	//	revanche_answer.Draw(screen);
	//	return;
	//}
	//else if (revanche_request.IsWaitingResponse())
	//{
	//	DrawWaitLines(screen);
//
	//	text = "ЖДЕМ";
	//	DrawTextCenter(screen, 24, text);
	//	//DrawString(screen, {64 - TextWidth(text) / 2, 24}, text);
	//	text = "ОТВЕТА";
	//	DrawTextCenter(screen, 32, text);
	//	//DrawString(screen, {64 - TextWidth(text) / 2, 32}, text);
	//	return;
	//}

	if (pause)
	{
		DrawWaitLines(screen);

		DrawRectangle(screen, { 2, 2 }, { 60, 60 }, BlackColor);

		pause_menu.Draw(screen);

		if (winner != 0)
		{
			text = (winner == 1) ? "ВЫ ВЫИГРАЛИ" : "ВЫ ПРОИГРАЛИ";
			leto::graphics::DrawString(IScreen::ToHandle(&screen), {64 - int(leto::graphics::GetTextWidth(text, font, {1,1}) / 2), 4}, text, font, BlackColor, WhiteColor, {1,1});
		}
		return;
	}
	 
	cursor.Draw(screen, {65, 1});

	if (my_move && !show_res_timer.Expired(false))
	{
		float progress = show_res_timer.GetProgress();

		DrawLines(screen, {1, 2}, {10 * 6 + 1, 10 * 6 + 1}, progress < 0.25f ? 4 : 2);

		int sin_motion = static_cast<int>(2 * leto_api_v1->Math->sinf(50 * progress));

		/**
		 * 
		 * 
            leto_api_v1->Graphics->DrawBitmap(IScreen::ToHandle(&screen), 15, 35, BM_Popal_Outlined_rotated, BlackColor, false);
            leto_api_v1->Graphics->DrawBitmap(IScreen::ToHandle(&screen), 15, 35, BM_Popal_Big_rotated,      WhiteColor, false);
            leto_api_v1->Graphics->DrawBitmap(IScreen::ToHandle(&screen), 95, 35, BM_Ubil_Outlined_rotated,  BlackColor, false);
            leto_api_v1->Graphics->DrawBitmap(IScreen::ToHandle(&screen), 95, 35, BM_Ubil_Big_rotated,       WhiteColor, false);

		 */

		if (show_res == BattleshipField::AttackResult::POPAL)
		{
			leto_api_v1->Graphics->DrawBitmap(IScreen::ToHandle(&screen), 6, progress < 0.25f ? 20 + sin_motion : 20, BM_Popal_Sticker, BlackColor, false);
			leto_api_v1->Graphics->DrawBitmap(IScreen::ToHandle(&screen), 6, progress < 0.25f ? 20 + sin_motion : 20, BM_Popal_Top, WhiteColor, false);

		}
		else if (show_res == BattleshipField::AttackResult::UBIL)
		{
			leto_api_v1->Graphics->DrawBitmap(IScreen::ToHandle(&screen), 6, 20 + sin_motion, BM_Ubil_Sticker, BlackColor, false);
			leto_api_v1->Graphics->DrawBitmap(IScreen::ToHandle(&screen), 6, 20 + sin_motion, BM_Ubil_Top, WhiteColor, false);
		}
	}

	if (web_mode)
	{
		if (!OppOnline())
		{
			DrawWaitLines(screen);

			text = "СВЯЗЬ С";
			leto::graphics::DrawString(IScreen::ToHandle(&screen), {64 - int(leto::graphics::GetTextWidth(text, font, {1,1}) / 2), 20}, text, font, WhiteColor, BlackColor, {1,1});
			text = opp_name;
			leto::graphics::DrawString(IScreen::ToHandle(&screen), {64 - int(leto::graphics::GetTextWidth(text, font, {1,1}) / 2), 28}, text, font, BlackColor, WhiteColor, {1,1});
			text = "ПОТЕРЯНА";
			leto::graphics::DrawString(IScreen::ToHandle(&screen), {64 - int(leto::graphics::GetTextWidth(text, font, {1,1}) / 2), 36}, text, font, WhiteColor, BlackColor, {1,1});
			return;

		}
		else if (!OppReady())
		{
			DrawWaitLines(screen);

			text = "ЖДЕМ";
			leto::graphics::DrawString(IScreen::ToHandle(&screen), {64 - int(leto::graphics::GetTextWidth(text, font, {1,1}) / 2), 20}, text, font, WhiteColor, BlackColor, {1,1});
			text = "ИГРУ С";
			leto::graphics::DrawString(IScreen::ToHandle(&screen), {64 - int(leto::graphics::GetTextWidth(text, font, {1,1}) / 2), 28}, text, font, WhiteColor, BlackColor, {1,1});
			text = opp_name;
			leto::graphics::DrawString(IScreen::ToHandle(&screen), {64 - int(leto::graphics::GetTextWidth(text, font, {1,1}) / 2), 36}, text, font, BlackColor, WhiteColor, {1,1});
			return;
		}
	}

	// Анимация поверх всего
	//cursor_animation.Tick();
}

void GameScene::Loop()
{
	if (web_mode)
	{
		data_processor.Loop();
	}

	if (pause_multi_press_handler.MultiPressed(false))
	{
		if (left_hold_handler.Holded(150, ButtonHoldHandler::OnHoldPolicy::KEEP) && 
			right_hold_handler.Holded(150, ButtonHoldHandler::OnHoldPolicy::KEEP))
		{
			pause = true;

			left_hold_handler.Release();
			right_hold_handler.Release();
		}
	}
	else if (!web_mode || OppReady())
	{
		if (left_hold_handler.WaitHolded(300, 100))
		{
			if (cursor.IsActive())
				cursor.Left();
		}
		else if (right_hold_handler.WaitHolded(300, 100))
		{
			if (cursor.IsActive())
				cursor.Right();
		}

		if (up_hold_handler.WaitHolded(300, 100))
		{
			if (cursor.IsActive())
				cursor.Up();
		}
		else if (down_hold_handler.WaitHolded(300, 100))
		{
			if (cursor.IsActive())
				cursor.Down();
		}
	}

	//if (ready_request.IsWaitingResponse() && check_ready_timer.Expired())
	//{
	//	//WebMessage msg_out = MakeGameMessage();
////
	//	//ready_request.MakeRequest(msg_out);
//
	//	/// TODO:
	//	//WebAckOut(msg_out);
//
	//	check_ready_timer.Start();
	//}

	int cur_row, cur_col;
	cursor.GetCell(cur_row, cur_col);
	opp_field->SetCursorPos(cur_row, cur_col);

	int prev_winner = winner;
	if (opp_field->ShipsCount() == 10)
	{
		winner = 1;
	}
	else if (my_field->AliveShipsCount() == 0)
	{
		winner = 2;
	}

	// Срабатывает один раз при определении победителя
	if (prev_winner == 0 && winner != 0)
	{
		pause = true;
		RefreshPauseMenu();
		ClearSave();
	} 

	cursor.SetActive(!winner);

	if (web_mode)
	{
		CheckStages();
	}

	opp_field->SetCursorActive(cursor.IsActive());
}

//void GameScene::WebIn(const WebMessage& msg_in)
//{
//	if (!web_mode)
//		return;
//
//	// Если не относится к фазе игры
//	if (msg_in.data[4] != 0x03)
//		return;
//
//	// Реванш
//	if (revanche_request.ProcessRequest(msg_in))
//		return;
//
//	uint8_t resp;
//	if (revanche_request.ProcessResponse(msg_in, resp))
//	{
//		// Подтверждение
//		if (resp == YES_RESPONSE)
//		{
//			switch_revanche = true;
//			scene_manager->SwitchScene((uint32_t)Battleship_Scene::PLACE_SHIPS);
//		}
//		// Отказ
//		else if (resp == NO_RESPONSE)
//		{
//			scene_manager->SwitchScene((uint32_t)Battleship_Scene::MAIN);
//		}
//		return;
//	}
//
//	if (ready_request.ProcessResponse(msg_in))
//	{
//		ready = true;
//	}
//	else if (ready_request.ProcessRequest(msg_in))
//	{
//		WebMessage msg_out = msg_in;
//		ready_request.MakeResponse(msg_out, 1);
//		/// TODO:
//		//WebAckOut(msg_out);
//	}
//
//	if (end_request.ProcessRequest(msg_in))
//	{
//		scene_manager->SwitchScene((uint32_t)Battleship_Scene::MAIN);
//	}
//
//	// Если определен победитель, не учитываем атаки и результаты атак (чтобы лишний раз не сохраняться)
//	if (winner)
//		return;
//
//	int row = -1, col = -1;
//
//	// Координаты
//	if (msg_in.data[6])
//		row = msg_in.data[6] - 1;
//	if (msg_in.data[7])
//		col = msg_in.data[7] - 1;
//
//	WebMessage msg_out = msg_in;
//	// Атака
//	if (fire_request.ProcessRequest(msg_in))
//	{
//		BattleshipField::AttackResult res;
//		res = my_field->Attack(row, col);
//		Save();
//
//		fire_request.MakeResponse(msg_out, (uint8_t) res + 1);
//		/// TODO:
//		//WebAckOut(msg_out);
//	}
//	// Результат атаки
//	else if (fire_request.ProcessResponse(msg_in, resp))
//	{
//		BattleshipField::AttackResult res = (BattleshipField::AttackResult) (resp - 1);
//		opp_field->PutAttackResult(row, col, res);
//		Save();
//		if (res == BattleshipField::AttackResult::MIMO)
//			my_move = false;
//		else
//			ShowResult(res);
//	}
//}
//
//void GameScene::WebAckIn(const WebMessage& msg_in)
//{
//	if (!web_mode)
//		return;
//
//	// Если не относится к фазе игры
//	if (msg_in.data[4] != 0x03)
//		return;
//
//	// Получено эхо атаки соперника по полю хозяина
//	uint8_t resp{};
//	if (fire_request.IsResponse(msg_in, resp))
//	{
//		BattleshipField::AttackResult res = (BattleshipField::AttackResult)(resp - 1);
//		if (res == BattleshipField::AttackResult::MIMO)
//			my_move = true;
//	}
//
//	// Получено эхо ответа 
//	if (ready_request.IsResponse(msg_in))
//	{
//		ready = true;
//	}
//}
