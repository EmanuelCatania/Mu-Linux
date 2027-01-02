#pragma once

// Contraseña de la cuenta en UTF-8.
//
// El tope es el de bcrypt, que sólo usa los primeros 72 bytes: 72 letras sin
// tilde, 36 con tilde o 24 caracteres chinos.  Se cuenta en bytes porque una
// contraseña cortada en silencio aceptaría otra distinta.  El mínimo se cuenta
// en caracteres.  La web usa las mismas reglas (web/lib/account-password.js).
//
// La cuenta y la contraseña secundaria siguen siendo ASCII de 10 bytes.
#define ACCOUNT_PASSWORD_SIZE   72
#define ACCOUNT_PASSWORD_BUFFER (ACCOUNT_PASSWORD_SIZE + 1)
#define ACCOUNT_PASSWORD_MIN    6

namespace PasswordRules
{
	// Caracteres (code points) de un texto UTF-8, o -1 si está mal formado o
	// lleva caracteres de control.
	inline int Length(const char* text)
	{
		const unsigned char* p = (const unsigned char*)text;

		int count = 0;

		while (*p != 0)
		{
			unsigned int c = *p++;

			int extra = 0;

			if (c < 0x80)
			{
				extra = 0;
			}
			else if (c >= 0xC2 && c <= 0xDF)
			{
				extra = 1;
				c &= 0x1F;
			}
			else if (c >= 0xE0 && c <= 0xEF)
			{
				extra = 2;
				c &= 0x0F;
			}
			else if (c >= 0xF0 && c <= 0xF4)
			{
				extra = 3;
				c &= 0x07;
			}
			else
			{
				return -1;
			}

			for (int n = 0; n < extra; n++)
			{
				if ((*p & 0xC0) != 0x80)
				{
					return -1;
				}

				c = (c << 6) | (*p++ & 0x3F);
			}

			if ((extra == 2 && c < 0x800) || (extra == 3 && c < 0x10000) || (c >= 0xD800 && c <= 0xDFFF) || c > 0x10FFFF)
			{
				return -1;
			}

			if (c < 0x20 || (c >= 0x7F && c < 0xA0))
			{
				return -1;
			}

			count++;
		}

		return count;
	}

	// Contraseña nueva aceptable.  `text` termina en NUL.
	inline bool IsValid(const char* text)
	{
		int bytes = 0;

		while (text[bytes] != 0)
		{
			if (++bytes > ACCOUNT_PASSWORD_SIZE)
			{
				return false;
			}
		}

		return Length(text) >= ACCOUNT_PASSWORD_MIN;
	}
}
