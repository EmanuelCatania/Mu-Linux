#pragma once

// Códigos de un solo uso por tiempo (TOTP, RFC 6238) para la contraseña
// secundaria en modo "app": HMAC-SHA1, 6 dígitos, pasos de 30 segundos.  Es lo
// que generan Google Authenticator, Authy y cualquier otra app del estilo.
//
// El secreto son 20 bytes al azar; viaja y se guarda en base32 (32 letras),
// que es como lo muestran las apps y como va dentro del QR.

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace Totp
{
	constexpr int SecretBytes = 20;
	constexpr int SecretChars = 32; // base32 de 20 bytes, sin relleno
	constexpr int Digits = 6;
	constexpr int StepSeconds = 30;

	namespace Detail
	{
		struct Sha1
		{
			std::uint32_t h[5] = { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u };
			std::uint8_t block[64] = {};
			std::uint64_t total = 0;
			int used = 0;

			static std::uint32_t Rol(std::uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }

			void Transform(const std::uint8_t* p)
			{
				std::uint32_t w[80];

				for (int i = 0; i < 16; i++)
				{
					w[i] = (std::uint32_t(p[i * 4]) << 24) | (std::uint32_t(p[i * 4 + 1]) << 16) | (std::uint32_t(p[i * 4 + 2]) << 8) | std::uint32_t(p[i * 4 + 3]);
				}

				for (int i = 16; i < 80; i++)
				{
					w[i] = Rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
				}

				std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];

				for (int i = 0; i < 80; i++)
				{
					std::uint32_t f, k;

					if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999u; }
					else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1u; }
					else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
					else { f = b ^ c ^ d; k = 0xCA62C1D6u; }

					const std::uint32_t t = Rol(a, 5) + f + e + k + w[i];

					e = d; d = c; c = Rol(b, 30); b = a; a = t;
				}

				h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
			}

			void Update(const void* data, std::size_t size)
			{
				const std::uint8_t* p = static_cast<const std::uint8_t*>(data);

				total += size;

				while (size > 0)
				{
					block[used++] = *p++;
					size--;

					if (used == 64)
					{
						Transform(block);
						used = 0;
					}
				}
			}

			void Final(std::uint8_t out[20])
			{
				const std::uint64_t bits = total * 8;
				const std::uint8_t one = 0x80;
				const std::uint8_t zero = 0;

				Update(&one, 1);

				while (used != 56)
				{
					Update(&zero, 1);
				}

				std::uint8_t len[8];

				for (int i = 0; i < 8; i++)
				{
					len[i] = std::uint8_t(bits >> (56 - i * 8));
				}

				Update(len, 8);

				for (int i = 0; i < 5; i++)
				{
					out[i * 4] = std::uint8_t(h[i] >> 24);
					out[i * 4 + 1] = std::uint8_t(h[i] >> 16);
					out[i * 4 + 2] = std::uint8_t(h[i] >> 8);
					out[i * 4 + 3] = std::uint8_t(h[i]);
				}
			}
		};

		inline void HmacSha1(const std::uint8_t* key, std::size_t keySize, const std::uint8_t* msg, std::size_t msgSize, std::uint8_t out[20])
		{
			std::uint8_t k[64] = {};

			if (keySize > 64)
			{
				Sha1 s;
				s.Update(key, keySize);
				s.Final(k);
			}
			else
			{
				std::memcpy(k, key, keySize);
			}

			std::uint8_t ipad[64], opad[64];

			for (int i = 0; i < 64; i++)
			{
				ipad[i] = k[i] ^ 0x36;
				opad[i] = k[i] ^ 0x5C;
			}

			std::uint8_t inner[20];

			Sha1 a;
			a.Update(ipad, 64);
			a.Update(msg, msgSize);
			a.Final(inner);

			Sha1 b;
			b.Update(opad, 64);
			b.Update(inner, 20);
			b.Final(out);
		}
	}

	// 20 bytes -> 32 letras [A-Z2-7] y el cero final.  `out` necesita 33 bytes.
	inline void EncodeSecret(const std::uint8_t secret[SecretBytes], char* out)
	{
		static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";

		for (int i = 0; i < SecretChars; i++)
		{
			const int bit = i * 5;
			const int byte = bit / 8;
			const int shift = bit % 8;

			unsigned value = unsigned(secret[byte]) << 8;

			if (byte + 1 < SecretBytes)
			{
				value |= secret[byte + 1];
			}

			out[i] = alphabet[(value >> (11 - shift)) & 0x1F];
		}

		out[SecretChars] = 0;
	}

	// false si el texto no son exactamente 32 letras de base32.
	inline bool DecodeSecret(const char* text, std::uint8_t secret[SecretBytes])
	{
		std::memset(secret, 0, SecretBytes);

		for (int i = 0; i < SecretChars; i++)
		{
			const char c = text[i];
			int value;

			if (c >= 'A' && c <= 'Z') { value = c - 'A'; }
			else if (c >= 'a' && c <= 'z') { value = c - 'a'; }
			else if (c >= '2' && c <= '7') { value = c - '2' + 26; }
			else { return false; }

			const int bit = i * 5;
			const int byte = bit / 8;
			const int shift = bit % 8;
			const unsigned spread = unsigned(value) << (11 - shift);

			secret[byte] |= std::uint8_t(spread >> 8);

			if (byte + 1 < SecretBytes)
			{
				secret[byte + 1] |= std::uint8_t(spread);
			}
		}

		return text[SecretChars] == 0;
	}

	// El código del paso `step` (segundos Unix / 30).
	inline int CodeAt(const std::uint8_t secret[SecretBytes], std::uint64_t step)
	{
		std::uint8_t counter[8];

		for (int i = 0; i < 8; i++)
		{
			counter[i] = std::uint8_t(step >> (56 - i * 8));
		}

		std::uint8_t mac[20];

		Detail::HmacSha1(secret, SecretBytes, counter, 8, mac);

		const int offset = mac[19] & 0x0F;

		const std::uint32_t bin = (std::uint32_t(mac[offset] & 0x7F) << 24) | (std::uint32_t(mac[offset + 1]) << 16) | (std::uint32_t(mac[offset + 2]) << 8) | std::uint32_t(mac[offset + 3]);

		return int(bin % 1000000u);
	}

	// Verifica `code` (6 dígitos) contra el paso actual y sus dos vecinos, para
	// tolerar el reloj corrido del teléfono.  Devuelve el paso que coincidió, o
	// 0 si ninguno.  Sólo se aceptan pasos posteriores a `lastStep`: un código
	// ya usado no vuelve a servir.
	inline std::uint64_t Verify(const std::uint8_t secret[SecretBytes], const char* code, std::uint64_t now, std::uint64_t lastStep)
	{
		int value = 0;

		for (int i = 0; i < Digits; i++)
		{
			if (code[i] < '0' || code[i] > '9')
			{
				return 0;
			}

			value = value * 10 + (code[i] - '0');
		}

		if (code[Digits] != 0)
		{
			return 0;
		}

		const std::uint64_t current = now / StepSeconds;

		std::uint64_t found = 0;

		for (int delta = -1; delta <= 1; delta++)
		{
			const std::uint64_t step = current + delta;

			// Sin corte temprano: el tiempo no depende de cuál coincide.
			if (CodeAt(secret, step) == value && step > lastStep && found == 0)
			{
				found = step;
			}
		}

		return found;
	}
}
