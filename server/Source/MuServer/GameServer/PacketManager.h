#pragma once

// Protocolo 15: CSimpleModulus se quitó; queda el XOR de HackCheck sobre los C1/C3.

class CPacketManager
{
public:

	CPacketManager();

	~CPacketManager();

	void Init();

	bool AddData(BYTE* lpBuff, int size);

	bool ExtractPacket(BYTE* lpBuff);

	void XorData(int start, int end);

private:

	BYTE m_buff[2048];

	DWORD m_size;

	BYTE m_XorFilter[32];
};

extern CPacketManager gPacketManager;
