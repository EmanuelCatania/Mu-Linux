-- Migracion: experiencia de 64 bits en la tabla Character (issue #140).
--
-- Cambia Experience de INT UNSIGNED (DWORD) a BIGINT UNSIGNED (QWORD) sin fallar
-- si ya esta migrada. No la ejecuta el servidor automaticamente: detener
-- GameServer/DataServer, hacer backup de la base y correr este archivo sobre la
-- misma base que usa el DataServer.
--
-- El protocolo GameServer <-> DataServer y el protocolo GameServer <-> cliente
-- (27) tambien pasan Experience/NextExperience a QWORD; ambos lados deben
-- actualizarse juntos.

USE MuOnline97;

SET @needs_exp_bigint = (
	SELECT COUNT(*) FROM information_schema.COLUMNS
	WHERE TABLE_SCHEMA = DATABASE()
	  AND TABLE_NAME = 'Character'
	  AND COLUMN_NAME = 'Experience'
	  AND COLUMN_TYPE <> 'bigint unsigned'
);

SET @sql = IF(@needs_exp_bigint > 0,
	'ALTER TABLE `Character` MODIFY `Experience` BIGINT UNSIGNED NULL DEFAULT 0',
	'SELECT 1');

PREPARE stmt FROM @sql;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SELECT COLUMN_NAME, COLUMN_TYPE, IS_NULLABLE, COLUMN_DEFAULT
FROM information_schema.COLUMNS
WHERE TABLE_SCHEMA = DATABASE()
  AND TABLE_NAME = 'Character'
  AND COLUMN_NAME = 'Experience';
