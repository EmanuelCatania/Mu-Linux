#include "stdafx.h"
#include "PacketManager.h"

CPacketManager gPacketManager;

CPacketManager::CPacketManager()
{
	this->Init();
}

CPacketManager::~CPacketManager()
{

}

void CPacketManager::Init()
{
	memset(this->m_buff, 0, sizeof(this->m_buff));

	this->m_size = 0;

	this->m_XorFilter[0] = 0xE7;

	this->m_XorFilter[1] = 0x6D;

	this->m_XorFilter[2] = 0x3A;

	this->m_XorFilter[3] = 0x89;

	this->m_XorFilter[4] = 0xBC;

	this->m_XorFilter[5] = 0xB2;

	this->m_XorFilter[6] = 0x9F;

	this->m_XorFilter[7] = 0x73;

	this->m_XorFilter[8] = 0x23;

	this->m_XorFilter[9] = 0xA8;

	this->m_XorFilter[10] = 0xFE;

	this->m_XorFilter[11] = 0xB6;

	this->m_XorFilter[12] = 0x49;

	this->m_XorFilter[13] = 0x5D;

	this->m_XorFilter[14] = 0x39;

	this->m_XorFilter[15] = 0x5D;

	this->m_XorFilter[16] = 0x8A;

	this->m_XorFilter[17] = 0xCB;

	this->m_XorFilter[18] = 0x63;

	this->m_XorFilter[19] = 0x8D;

	this->m_XorFilter[20] = 0xEA;

	this->m_XorFilter[21] = 0x7D;

	this->m_XorFilter[22] = 0x2B;

	this->m_XorFilter[23] = 0x5F;

	this->m_XorFilter[24] = 0xC3;

	this->m_XorFilter[25] = 0xB1;

	this->m_XorFilter[26] = 0xE9;

	this->m_XorFilter[27] = 0x83;

	this->m_XorFilter[28] = 0x29;

	this->m_XorFilter[29] = 0x51;

	this->m_XorFilter[30] = 0xE8;

	this->m_XorFilter[31] = 0x56;
}

bool CPacketManager::AddData(BYTE* lpBuff, int size)
{
	if (size <= 0 || size >= 2048)
	{
		return false;
	}

	memcpy(this->m_buff, lpBuff, size);

	this->m_size = size;

	return true;
}

bool CPacketManager::ExtractPacket(BYTE* lpBuff)
{
	int size, end;

	switch (this->m_buff[0])
	{
		case 0xC1:
		{
			size = this->m_buff[1];

			end = 2;

			break;
		}

		case 0xC2:
		{
			size = MAKEWORD(this->m_buff[2], this->m_buff[1]);

			end = 3;

			break;
		}

		default:
		{
			return false;
		}
	}

	if (this->m_size < ((DWORD)size))
	{
		return false;
	}

	this->XorData((size - 1), end);

	memcpy(lpBuff, this->m_buff, size);

	return true;
}

void CPacketManager::XorData(int start, int end)
{
	if (start < end)
	{
		return;
	}

	for (int n = start; n > end; n--)
	{
		this->m_buff[n] ^= this->m_buff[n - 1] ^ this->m_XorFilter[n % 32];
	}
}
