#include <stdio.h>
#include <string.h>
#include "operations.h"

static void print_regex_error(int error_code, const regex_t* compiled_regex){ // вывод ошибки в stderr
	char message_buffer[256]; // буфер, куда regerror записывает ошибку
	regerror(error_code, compiled_regex, message_buffer, sizeof message_buffer); // перевод ошибки в текст
	fprintf(stderr, "%s\n", message_buffer); // выводим текст ошибки в поток ошибок
}

int op_compile(regex_t* compiled_regex, const char* pattern_text){ // компилируем шаблон
	int compile_result = regcomp(compiled_regex, pattern_text, REG_EXTENDED); // компиляция с флагом, включающим расширенные регулярные выражения
	if (compile_result != 0){ // если шаблон не скомпилировался
		print_regex_error(compile_result, compiled_regex); // выводим ошибку
        	return -1; // ошибка с кодом -1
	}
	return 0;
}

int op_matches(const regex_t* compiled_regex, const char* input_line){ // проверка совпадений с шаблоном
	int exec_result = regexec(compiled_regex, input_line, 0, NULL, 0); // поиск
	if (exec_result == 0){ // если совпадение найдено
		return 1; // строка подходит под шаблон
	}
	if (exec_result == REG_NOMATCH){ // если совпадения нет
		return 0; // строка не подходит под шаблон
	}
	print_regex_error(exec_result, compiled_regex); //иначе - ошибка
	return -1; // ошибка с кодом -1
}

int op_replace(const regex_t* compiled_regex, const char* input_line, const char* replacement_text, FILE* output_file){ // заменяет совпадения и записывает итог в файл
	size_t line_length = strlen(input_line); // длина исходной строки без символа завершения строки
	size_t search_position = 0; // позиция в строке, с которой ищем следующее совпадение
	int last_match_was_nonempty = 0; // 1, если прошлое совпадение было непустым и закончилось ровно в search_position
	int keep_searching = 1; // 1 - продолжаем искать совпадения, 0 - поиск закончен

	while (keep_searching){ // повторяем поиск, пока не закончим
		regmatch_t match; // сюда regexec запишет границы найденного совпадения
		int exec_flags = 0; // флаги для regexec
		if (search_position > 0){ // если мы ищем не с самого начала строки
			exec_flags = REG_NOTBOL; // символ ^ не должен совпадать с серединой строки
		}

		int exec_result = regexec(compiled_regex, input_line + search_position, 1, &match, exec_flags); // ищем совпадение в оставшейся части строки

		if (exec_result == REG_NOMATCH){ // если больше совпадений нет
			keep_searching = 0; // заканчиваем поиск
		} else if (exec_result != 0){ // если regexec вернул ошибку
			print_regex_error(exec_result, compiled_regex); // выводим ошибку
			return -1; // ошибка с кодом -1
		} else {
			size_t match_start = search_position + match.rm_so; // начало совпадения, считая от начала всей строки
			size_t match_end = search_position + match.rm_eo; // конец совпадения, считая от начала всей строки
			int is_empty_match = (match_start == match_end); // 1, если совпадение пустое (нулевой длины)

			if (is_empty_match && match_start == search_position && last_match_was_nonempty){ // пустое совпадение сразу после непустого
				if (search_position == line_length){ // если мы уже в конце строки
					keep_searching = 0; // заканчиваем поиск
				} else {
					fputc(input_line[search_position], output_file); // копируем один символ строки в файл
					search_position++; // сдвигаемся на символ вперёд
					last_match_was_nonempty = 0; // прошлое совпадение не стоит вплотную к текущей позиции
				}
			} else { // обычный случай: совпадение надо заменить
				fwrite(input_line + search_position, 1, match_start - search_position, output_file); // пишем текст между прошлой позицией и совпадением
				fputs(replacement_text, output_file); // вместо совпадения пишем текст замены

				if (!is_empty_match){ // если совпадение непустое
					search_position = match_end; // продолжим поиск сразу после совпадения
					last_match_was_nonempty = 1; // запоминаем, что совпадение было непустым
				} else if (match_start == line_length){ // пустое совпадение в самом конце строки
					search_position = line_length; // больше нечего копировать
					keep_searching = 0; // поиск закончен
				} else { // пустое совпадение в середине строки
					fputc(input_line[match_start], output_file); // копируем один символ, чтобы не зациклиться на одном месте
					search_position = match_start + 1; // продолжаем поиск после скопированного символа
					last_match_was_nonempty = 0; // последнее совпадение было пустым
				}
			} 
		} 
	} 

	fwrite(input_line + search_position, 1, line_length - search_position, output_file); // пишем остаток строки после последнего совпадения

	if (ferror(output_file)){ // проверяем, не было ли ошибок при записи в файл
		fprintf(stderr, "Ошибка записи\n"); // сообщаем об ошибке записи
		return -1; // ошибка с кодом -1
	}
	return 0;
}
