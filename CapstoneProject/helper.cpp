#pragma once
#include <string>
#include <iostream>

using namespace std;

pair<char*, size_t> create_buffer(int value, size_t width) {
  char* buffer = new char[width];

  int value_int = value;
  int reversed = 1;
  
  while (value_int) {
    reversed *= 10;
    reversed += value_int % 10;
    value_int /= 10;
  }

  size_t index = 0;
  while (reversed > 1) {
    buffer[index++] = (reversed % 10) + '0';
    reversed /= 10;
  }

  return { buffer, index };
}

void shift_buffer(
  char* &buffer,
  int width,
  size_t length,
  size_t shift
) {
  char* shifted_buffer = new char[width];

  for (size_t i = 0; i < shift; ++i)
    shifted_buffer[i] = ' ';

  for (size_t i = 0; i < length; ++i)
    shifted_buffer[i + shift] = buffer[i];

  for (size_t i = length + shift; i < width; ++i)
    shifted_buffer[i] = ' ';

  delete[] buffer;
  buffer = shifted_buffer;
}

string str_int_2f_al(int value, size_t width) {
  pair<char*, size_t> buffer_data = create_buffer(value, width);
  
  char* buffer = buffer_data.first;
  size_t length = buffer_data.second;

  shift_buffer(buffer, width, length, 0);
  return string(buffer);
}

string str_int_2f_ac(int value, size_t width) {
  pair<char*, size_t> buffer_data = create_buffer(value, width);
  
  char* buffer = buffer_data.first;
  size_t length = buffer_data.second;

  shift_buffer(buffer, width, length, (width - length) / 2);
  return string(buffer);
}

string str_int_2f_ar(int value, size_t width) {
  pair<char*, size_t> buffer_data = create_buffer(value, width);
  
  char* buffer = buffer_data.first;
  size_t length = buffer_data.second;

  shift_buffer(buffer, width, length, width - length);
  return string(buffer);
}

string str_dbl_2f_al(double value, size_t width) {
  pair<char*, size_t> buffer_data = create_buffer((int) value, width);
  
  char* buffer = buffer_data.first;
  size_t index = buffer_data.second;

  if (index < width) buffer[index++] = '.';
  if (index < width) buffer[index++] = ((int) (value * 10) % 10) + '0';
  if (index < width) buffer[index++] = ((int) (value * 100) % 10) + '0';

  shift_buffer(buffer, width, index, 0);

  return string(buffer);
}

string str_dbl_2f_ac(double value, size_t width) {
  pair<char*, size_t> buffer_data = create_buffer((int) value, width);
  
  char* buffer = buffer_data.first;
  size_t index = buffer_data.second;

  if (index < width) buffer[index++] = '.';
  if (index < width) buffer[index++] = ((int) (value * 10) % 10) + '0';
  if (index < width) buffer[index++] = ((int) (value * 100) % 10) + '0';

  shift_buffer(buffer, width, index, (width - index) / 2);

  return string(buffer);
}

string str_dbl_2f_ar(double value, size_t width) {
  pair<char*, size_t> buffer_data = create_buffer((int) value, width);
  
  char* buffer = buffer_data.first;
  size_t index = buffer_data.second;

  if (index < width) buffer[index++] = '.';
  if (index < width) buffer[index++] = ((int) (value * 10) % 10) + '0';
  if (index < width) buffer[index++] = ((int) (value * 100) % 10) + '0';

  shift_buffer(buffer, width, index, width - index);

  return string(buffer);
}

