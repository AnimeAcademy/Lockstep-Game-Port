//---------------------------------------------------------
// file:	LockstepHostingState.cpp
// author:	Matthew Picioccio
// email:	matthew.picioccio@digipen.edu
//
// brief:	Global functions for the "Hosting Lockstep" game state
//
// Copyright © 2020 DigiPen, All rights reserved.
//---------------------------------------------------------
#include <iostream>
#include <WinSock2.h>
#include <WS2tcpip.h>
#include "cprocessing.h"
#include "LockstepHostingState.h"
#include "LockstepConfiguringState.h"
#include "PlayGameState.h"
#include "LockstepGame.h"


u_short hosting_port;
SOCKET hosting_socket;
std::string hosting_text;


/// <summary>
/// Handles errors from socket functions, including transitioning to different game states.
/// </summary>
/// <param name="error_text">Text that describes the error.</param>
/// <remarks>WSAGetLastError will be included in the output by this function.</remarks>
/// <returns>True if the error is "fatal" and the calling function should stop; false if it can be ignored.</returns>
bool LockstepHostingState_HandleSocketError(const char* error_text)
{
	const auto wsa_error = WSAGetLastError();

	// ignore WSAEWOULDBLOCK
	if (wsa_error == WSAEWOULDBLOCK)
	{
		return false;
	}

	// log unexpected errors and return to the default game mode
	std::cerr << error_text << wsa_error << std::endl;
	PlayDefaultGame();
	closesocket(hosting_socket);
	return true;
}


/// <summary>
/// Handles entry into this game state
/// </summary>
void LockstepHostingState_Init()
{
	// establish the description text
	hosting_text = "Hosting on ";
	hosting_text += std::to_string(hosting_port);
	hosting_text += ", waiting for other player...";

	//create the UDP socket for hosting a lockstep game server
	// -- note the pattern from LockstepConnectingState.cpp... and make sure you're handling errors!
	// -- note the pattern for calling the _HandleSocketError function... you'll want to use that pattern again for all other socket functions!
	hosting_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if ((hosting_socket == INVALID_SOCKET) &&
		LockstepHostingState_HandleSocketError("Error creating lockstep hosting socket: "))
	{
		return;
	}
	
	//DONE: set the socket as non-blocking
	u_long nonBlocking = 1;
	if (ioctlsocket(hosting_socket, FIONBIO, &nonBlocking) == SOCKET_ERROR) {
		LockstepHostingState_HandleSocketError("ioctlsocket: ");
		return;
	}
	//DONE: bind the hosting socket to the specified port on the local machine (127.0.0.1)
	//set address 
	sockaddr_in addr{};
	addr.sin_family = AF_INET;
	addr.sin_port = htons(hosting_port);
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

	if (bind(hosting_socket, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
		LockstepHostingState_HandleSocketError("bind: ");
		return;
	}

	std::cout << "Hosting a game server on port " << hosting_port << std::endl;
}


/// <summary>
/// Per-frame update for this game state.
/// </summary>
void LockstepHostingState_Update()
{
	// if ESC is pressed, "back up" to the configuring state
	if (CP_Input_KeyTriggered(KEY_ESCAPE))
	{
		closesocket(hosting_socket);
		ConfigureLockstep();
		return;
	}

	//DONE: attempt to receive a message from a connecting client, using recvfrom
	// -- note that this must be recvfrom, since we don't (yet) know the identity of the other machine...
	char buf[1500];
	sockaddr_in clientAddr{};
	int addrLen = sizeof(clientAddr);
	int res = recvfrom(hosting_socket, buf, sizeof(buf), 0, (sockaddr*)&clientAddr, &addrLen);
	if (res == SOCKET_ERROR && LockstepHostingState_HandleSocketError("recvfrom: ")) {
		return;
	}
	// if any bytes are received (don't bother to parse):
	if (res > 0)
	{
		std::cout << "Received a message from a potential player, acknowledging..." << std::endl;
		
		//DONE: Connect the UDP socket to the client.
		if (connect(hosting_socket, (sockaddr*)&clientAddr, addrLen) == SOCKET_ERROR) {
			LockstepHostingState_HandleSocketError("connect: ");
			return;
		}

		const char message[] = "LetUsBegin";
		if (send(hosting_socket, message, sizeof(message) - 1, 0) == SOCKET_ERROR) {
			LockstepHostingState_HandleSocketError("send: ");
			return;
		}
		
		// -- move on to lockstep gameplay, using the hosting socket, in host mode
		std::cout << "Successfully hosting a game on port " << hosting_port << " with another user, moving on to gameplay..." << std::endl;
		PlayGame(new LockstepGame(hosting_socket, true));
		return;
	}

	// clear the background
	CP_Graphics_ClearBackground(CP_Color_Create(0, 0, 40, 255));

	// draw the description text
	CP_Settings_TextSize(30);
	CP_Settings_TextAlignment(CP_TEXT_ALIGN_H_LEFT, CP_TEXT_ALIGN_V_TOP);
	CP_Settings_Fill(CP_Color_Create(255, 255, 255, 255));
	CP_Font_DrawText(hosting_text.c_str(), 0.0f, 0.0f);
	CP_Font_DrawText("ESC to go back", 0.0f, 40.0f);
}


/// <summary>
/// Handles departure from this game state.
/// </summary>
void LockstepHostingState_Exit()
{
	// do not close the socket!
	// -- it might have been handed off to gameplay
	// -- all other exits should close the socket (i.e. HandleSocketError)
}


/// <summary>
/// Starts the user experience to attempt to host a lockstep-networked game.
/// </summary>
void HostLockstep(const u_short port)
{
	hosting_port = port;
	CP_Engine_SetNextGameStateForced(LockstepHostingState_Init, LockstepHostingState_Update, LockstepHostingState_Exit);
}