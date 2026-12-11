#define _POSIX_C_SOURCE 200809L 
#include <stdio.h> 
#include <stdlib.h> 
#include <string.h>
#include "operations.h"

static int parse_command(char* command_text, int* is_delete_command, char** search_pattern, char** replacement_text){ // команда, шаблон и текст замены
	size_t command_length = strlen(command_text); // длина строки с командой
	*replacement_text = ""; // текст замены

	if (command_text[0] == 's' && command_text[1] == '/'){ // если команда начинается с "s/", то это замена
		char* pattern_start = command_text + 2; // шаблон начинается после "s/"
		char* pattern_end_slash = strchr(pattern_start, '/'); // ищем '/', которым заканчивается шаблон
		if (pattern_end_slash == NULL){ // если второго '/' нет
			return -1; // команда записана неверно
		}
		*pattern_end_slash = '\0'; // обрываем строку на '/', получается чистый шаблон

		char* replacement_start = pattern_end_slash + 1; // текст замены начинается сразу после этого '/'
		size_t replacement_length = strlen(replacement_start); // длина оставшейся части команды
		if (replacement_length == 0 || replacement_start[replacement_length - 1] != '/'){ // проверка наличия посленднего '/'
			return -1; // команда записана неверно
		}
		replacement_start[replacement_length - 1] = '\0'; // убираем последний '/', получается чистый текст замены
		if (strchr(replacement_start, '/') != NULL){ // внутри текста лишний '/'
			return -1;
		}

		*is_delete_command = 0; // это команда замены, не удаления
		*search_pattern = pattern_start; // отдаём шаблон вызывающему коду
		*replacement_text = replacement_start; // отдаём текст замены вызывающему коду
		return 0;
	}

	if (command_text[0] == '/' && command_length >= 3 && command_text[command_length - 2] == '/' && command_text[command_length - 1] == 'd'){ // если команда заканчивается на'd'
		command_text[command_length - 2] = '\0'; // отрезаем "/d"
		char* pattern_start = command_text + 1; // шаблон начинается после первого '/'
		if (strchr(pattern_start, '/') != NULL){ // проверка лишнего '/' в строке
			return -1; // лишний '/'
		}

		*is_delete_command = 1; // команда удаления
		*search_pattern = pattern_start; // отдаём шаблон вызывающему коду
		return 0;
	}

	return -1;
}

static int process_lines(FILE* source_file, FILE* temp_file, const regex_t* compiled_regex, int is_delete_command, const char* replacement_text){ // прочитываем файл пострчно
	char* current_line = NULL; // буфер с текущей строкой
	size_t line_capacity = 0; // размер буфера
	ssize_t bytes_read; // сколько байт прочитал getline
	int process_status = 0; // итог

	while ((bytes_read = getline(&current_line, &line_capacity, source_file)) != -1){ // читаем строки, пока файл не закончится
		size_t line_length = (size_t)bytes_read; // длина прочитанной строки вместе с '\n'

		int had_newline = 0; // чеккер новой строки
		if (line_length > 0 && current_line[line_length - 1] == '\n'){ // если последний символ перевод строки
			had_newline = 1; // запоминаем, что '\n' был
			current_line[line_length - 1] = '\0'; // убираем '\n' из строки для шаблона
		}

		if (is_delete_command){ // если выполняем команду удаления
			int line_matches = op_matches(compiled_regex, current_line); // проверяем, подходит ли строка под шаблон
			if (line_matches < 0){ // если проверка закончилась ошибкой
				process_status = -1; // запоминаем ошибку
				break; // прекращаем обработку
			}
			if (line_matches == 1){ // если строка подходит под шаблон
				continue; // продолжаем
			}
			if (fputs(current_line, temp_file) == EOF){ // строка не подошла
				process_status = -1; // запоминаем ошибку
				break; // прекращаем обработку
			}
		} else { // иначе выполняем команду замены
			if (op_replace(compiled_regex, current_line, replacement_text, temp_file) != 0){ // заменяем совпадения и пишем строку в файл
				process_status = -1; // запоминаем ошибку
				break; // прекращаем обработку
			}
		}

		if (had_newline){ // если у строки был '\n'
			if (fputc('\n', temp_file) == EOF){ // возвращаем '\n' на место
				process_status = -1; // запоминаем ошибку
				break; // прекращаем обработку
			}
		}
	}

	if (process_status == 0 && ferror(source_file)){ // если цикл завершился из-за ошибки чтения
		fprintf(stderr, "Ошибка чтения файла\n"); // выводим ошибку
		process_status = -1; // запоминаем ошибку
	}
	free(current_line); // освобождаем память буфера строки
	return process_status; // возвращаем итог
}

static int edit_file(const char* file_path, const regex_t* compiled_regex, int is_delete_command, const char* replacement_text){ // меняем исходный файл
	FILE* source_file = fopen(file_path, "r+"); // открываем исходный файл с правами на запись
	if (source_file == NULL){ // если файл не удалось открыть
      		perror(file_path); // выводим ошибку
		return -1;
	}

	char* temp_path = malloc(strlen(file_path) + 5); // выделяем память под имя временного файла: путь + ".tmp" (4 символа) + '\0'
	if (temp_path == NULL){ // если память не выделилась
		fprintf(stderr, "Ошибка памяти\n"); // выводим ошибку
		fclose(source_file); // закрываем файл
		return -1;
	}
	sprintf(temp_path, "%s.tmp", file_path); // составляем имя временного файла: путь + ".tmp"

	FILE* temp_file = fopen(temp_path, "w"); // создаём временный файл для записи результата
	if (temp_file == NULL){ // если временный файл создать не удалось
		perror(temp_path); // выводим ошибку
		fclose(source_file); // закрываем исходный файл
		free(temp_path); // освобождаем память
		return -1;
	}

	int edit_status = process_lines(source_file, temp_file, compiled_regex, is_delete_command, replacement_text); // проверка обработки файла

	fclose(source_file); // закрываем исходный файл
	if (fclose(temp_file) != 0){ // закрываем временный файл и проверяем, что данные дошли
		fprintf(stderr, "Ошибка записи %s\n", temp_path); // запись не удалась
		edit_status = -1; // запоминаем ошибку
	}

	if (edit_status == 0 && rename(temp_path, file_path) != 0){ // если всё хорошо, подменяем исходный файл временным
		perror("rename"); // выводим ошибку, замена не удалась
		edit_status = -1; // запоминаем ошибку
	}
	if (edit_status != 0){ // если где-то была ошибка
		remove(temp_path); // удаляем временный файл, исходный остаётся нетронутым
	}
	free(temp_path); // освобождаем память
	return edit_status; // возвращаем итог
}

int main(int argc, char** argv){
	if (argc != 3){ // проверка количества введённых аргументов
		fprintf(stderr, "Использование: %s <файл> 's/шаблон/текст/' | '/шаблон/d'\n", argv[0]); // выводим ошибку с шаблоном введённой команды
		return 1;
	}
	const char* file_path = argv[1]; // путь к файлу

	char* command_copy = strdup(argv[2]); // копия команды
	if (command_copy == NULL){ // если память не выделилась
		fprintf(stderr, "Ошибка памяти\n"); // выводим ошибку
		return 1;
	}

	int is_delete_command; // 1 - команда удаления, 0 - команда замены
	char* search_pattern; // шаблон (регулярное выражение), который будем искать
	char* replacement_text; // текст, на который заменяем совпадения
	if (parse_command(command_copy, &is_delete_command, &search_pattern, &replacement_text) != 0){ // разбираем команду на части
		fprintf(stderr, "Неизвестная команда: %s\n", argv[2]); // выводим ошибку, неизвестная команда
		free(command_copy); // освобождаем копию команды
		return 1;
	}
	if (search_pattern[0] == '\0'){ // если шаблон пустой
		fprintf(stderr, "Пустой шаблон поиска\n"); // выводим ошибку, пустой шаблолн
		free(command_copy); // освобождаем копию команды
		return 1;
	}

	regex_t compiled_regex; // скомпилированное регулярное выражение
	if (op_compile(&compiled_regex, search_pattern) != 0){ // компилируем шаблон один раз для всего файла
		free(command_copy); // освобождаем копию команды
		return 1;
	}

	int edit_status = edit_file(file_path, &compiled_regex, is_delete_command, replacement_text); // обрабатываем файл

	regfree(&compiled_regex); // освобождаем память, занятую регулярным выражением
	free(command_copy); // освобождаем копию команды

	if (edit_status != 0){ // если при обработке файла была ошибка
		return 1;
	}
	return 0;
}
