// commandParser.h
// Split input line into tokens

#pragma once

#include <string>
#include <vector>

/* Split on whitespace. Double quotes group text containing spaces:
 *     SET name "John Doe" -> {"SET", "name", "John Doe"}
 * An empty pair of quotes gives an empty token
 */
std::vector<std::string> tokenize(const std::string& line);
