#include "../include/minilang.h"

// Vérifier si le résultat est vrai
bool is_true(ExprResult result) {
    if (result.type == VAR_INT || result.type == VAR_BOOL) {
        return result.value.int_val != 0;
    } else if (result.type == VAR_FLOAT) {
        return result.value.float_val != 0.0;
    }
    return false;
}

// Déclaration forward pour call_function
ExprResult call_function(const char *func_name);

// Parser un facteur (nombre, variable, appel de fonction ou expression entre parenthèses)
static ExprResult factor_inner(void);

ExprResult parse_factor() {
    stack_check(TOK(current_token).line);
    return factor_inner();
}

static ExprResult factor_inner(void) {
    ExprResult result;
    memset(&result, 0, sizeof(result));
    result.type = VAR_INT;
    result.value.int_val = 0;
    result.is_array = 0;  // Initialiser à 0 par défaut
    
    Token token = TOK(current_token);
    
    // NOT logique
    if (token.type == TOKEN_NOT) {
        current_token++;
        ExprResult expr = parse_factor();
        result.type = VAR_INT;
        result.value.int_val = !is_true(expr);
        return result;
    }
    
    // Parenthèses
    if (token.type == TOKEN_LPAREN) {
        current_token++;
        result = evaluate_logical();
        if (TOK(current_token).type == TOKEN_RPAREN) {
            current_token++;
        }
        return result;
    }
    
    // Nombre
    if (token.type == TOKEN_NUMBER) {
        if (strchr(token.value, '.') != NULL) {
            result.type = VAR_FLOAT;
            result.value.float_val = atof(token.value);
        } else {
            result.type = VAR_INT;
            result.value.int_val = atoi(token.value);
        }
        current_token++;
        return result;
    }
    
    // CORRECTION: Chaîne littérale
    if (token.type == TOKEN_STRING) {
        result.type = VAR_STRING;
        result.value.str_val = token.value;  // Pointer directement vers le token
        current_token++;
        return result;
    }
    
    // Bool
    if (token.type == TOKEN_TRUE) {
        result.type = VAR_BOOL;
        result.value.int_val = 1;
        current_token++;
        return result;
    }
    
    if (token.type == TOKEN_FALSE) {
        result.type = VAR_BOOL;
        result.value.int_val = 0;
        current_token++;
        return result;
    }
    
    // Input - Lecture depuis stdin
    if (token.type == TOKEN_INPUT) {
        current_token++;
        
        // Vérifier (
        if (TOK(current_token).type != TOKEN_LPAREN) {
            print_error("'(' attendu après input", token.line);
            return result;
        }
        current_token++;
        
        // Prompt optionnel
        if (TOK(current_token).type == TOKEN_STRING) {
            printf("%s", TOK(current_token).value);
            fflush(stdout);
            current_token++;
        }
        
        // Vérifier )
        if (TOK(current_token).type != TOKEN_RPAREN) {
            print_error("')' attendu", token.line);
            return result;
        }
        current_token++;
        
        // Lire l'entrée
        char buffer[1024];
        if (fgets(buffer, sizeof(buffer), stdin) != NULL) {
            size_t len = strlen(buffer);
            if (len > 0 && buffer[len - 1] == '\n') {
                buffer[len - 1] = '\0';
            }
            result.type = VAR_STRING;
            result.value.str_val = tmp_str(strdup(buffer));
        } else {
            result.type = VAR_STRING;
            result.value.str_val = tmp_str(strdup(""));
        }
        
        return result;
    }
    
    // Variable ou appel de fonction
    if (token.type == TOKEN_IDENTIFIER) {
        char *name = token.value;
        current_token++;
        
        // Appel de fonction
        if (TOK(current_token).type == TOKEN_LPAREN) {
            current_token--; // Revenir pour l'appel
            return call_function(name);
        }
        
        // Variable simple ou tableau
        Variable *var = find_variable(name);
        
        if (var != NULL) {
            // Accès tableau
            if (TOK(current_token).type == TOKEN_LBRACKET) {
                current_token++;
                ExprResult index = evaluate_expression();
                if (TOK(current_token).type == TOKEN_RBRACKET) {
                    current_token++;
                }
                
                int idx = index.value.int_val;
                
                // Validation stricte des bornes
                if (var->type == VAR_ARRAY) {
                    if (idx < 0 || idx >= var->value.array_val.size) {
                        char error_msg[256];
                        snprintf(error_msg, sizeof(error_msg), 
                                "Index tableau hors limites: %d (taille: %d)", 
                                idx, var->value.array_val.size);
                        print_error(error_msg, TOK(current_token).line);
                        result.type = VAR_INT;
                        result.value.int_val = 0;
                        return result;
                    }
                    
                    result.type = var->value.array_val.elem_type;
                    if (var->value.array_val.elem_type == VAR_INT) {
                        result.value.int_val = var->value.array_val.int_array[idx];
                    } else if (var->value.array_val.elem_type == VAR_FLOAT) {
                        result.value.float_val = var->value.array_val.float_array[idx];
                    } else if (var->value.array_val.elem_type == VAR_STRING) {
                        const char *elem = var->value.array_val.str_array[idx];
                        result.value.str_val = tmp_str(strdup(elem ? elem : ""));
                        
                        // Support .length et .substring sur str[]
                        if (TOK(current_token).type == TOKEN_DOT) {
                            current_token++;
                            if (TOK(current_token).type == TOKEN_IDENTIFIER) {
                                char *method = TOK(current_token).value;
                                current_token++;
                                
                                if (strcmp(method, "length") == 0) {
                                    result.type = VAR_INT;
                                    result.value.int_val = strlen(result.value.str_val ? result.value.str_val : "");
                                } else if (strcmp(method, "substring") == 0) {
                                    if (TOK(current_token).type != TOKEN_LPAREN) {
                                        print_error("'(' attendu après substring", TOK(current_token).line);
                                        return result;
                                    }
                                    current_token++;
                                    
                                    ExprResult start = evaluate_expression();
                                    
                                    if (TOK(current_token).type != TOKEN_COMMA) {
                                        print_error("',' attendu dans substring", TOK(current_token).line);
                                        return result;
                                    }
                                    current_token++;
                                    
                                    ExprResult end = evaluate_expression();
                                    
                                    if (TOK(current_token).type != TOKEN_RPAREN) {
                                        print_error("')' attendu", TOK(current_token).line);
                                        return result;
                                    }
                                    current_token++;
                                    
                                    // Extraire la sous-chaîne
                                    int start_idx = start.value.int_val;
                                    int end_idx = end.value.int_val;
                                    const char *str = result.value.str_val ? result.value.str_val : "";
                                    int len = strlen(str);
                                    
                                    if (start_idx < 0) start_idx = 0;
                                    if (end_idx > len) end_idx = len;
                                    if (start_idx >= end_idx) {
                                        result.type = VAR_STRING;
                                        result.value.str_val = tmp_str(strdup(""));
                                    } else {
                                        int substr_len = end_idx - start_idx;
                                        char *substr = malloc(substr_len + 1);
                                        strncpy(substr, str + start_idx, substr_len);
                                        substr[substr_len] = '\0';
                                        result.type = VAR_STRING;
                                        result.value.str_val = tmp_str(substr);
                                    }
                                }
                            }
                        }
                    }
                }
                return result;
            }
            
            // Variable simple
            result.type = var->type;
            if (var->type == VAR_INT) {
                result.value.int_val = var->value.int_val;
            } else if (var->type == VAR_FLOAT) {
                result.value.float_val = var->value.float_val;
            } else if (var->type == VAR_STRING) {
                result.value.str_val = tmp_str(strdup(var->value.str_val ? var->value.str_val : ""));
                
                // Vérifier si on accède à .length ou .substring
                if (TOK(current_token).type == TOKEN_DOT) {
                    current_token++;
                    
                    if (TOK(current_token).type == TOKEN_IDENTIFIER) {
                        char *method = TOK(current_token).value;
                        current_token++;
                        
                        if (strcmp(method, "length") == 0) {
                            // Retourner la longueur de la chaîne
                            result.type = VAR_INT;
                            result.value.int_val = strlen(var->value.str_val ? var->value.str_val : "");
                        } else if (strcmp(method, "substring") == 0) {
                            // substring(start, end)
                            if (TOK(current_token).type != TOKEN_LPAREN) {
                                print_error("'(' attendu après substring", TOK(current_token).line);
                                return result;
                            }
                            current_token++;
                            
                            ExprResult start = evaluate_expression();
                            
                            if (TOK(current_token).type != TOKEN_COMMA) {
                                print_error("',' attendu dans substring", TOK(current_token).line);
                                return result;
                            }
                            current_token++;
                            
                            ExprResult end = evaluate_expression();
                            
                            if (TOK(current_token).type != TOKEN_RPAREN) {
                                print_error("')' attendu", TOK(current_token).line);
                                return result;
                            }
                            current_token++;
                            
                            // Extraire la sous-chaîne
                            int start_idx = start.value.int_val;
                            int end_idx = end.value.int_val;
                            const char *str = var->value.str_val ? var->value.str_val : "";
                            int len = strlen(str);
                            
                            // Validation
                            if (start_idx < 0) start_idx = 0;
                            if (end_idx > len) end_idx = len;
                            if (start_idx >= end_idx) {
                                result.type = VAR_STRING;
                                result.value.str_val = tmp_str(strdup(""));
                            } else {
                                int substr_len = end_idx - start_idx;
                                char *substr = malloc(substr_len + 1);
                                strncpy(substr, str + start_idx, substr_len);
                                substr[substr_len] = '\0';
                                result.type = VAR_STRING;
                                result.value.str_val = tmp_str(substr);
                            }
                        }
                    }
                }
            } else if (var->type == VAR_BOOL) {
                result.value.int_val = var->value.int_val;
            } else if (var->type == VAR_ARRAY) {
                // Retourner le tableau entier (pour return ou affectation)
                result.is_array = 1;
                result.type = VAR_ARRAY;
                result.value.array_val = var->value.array_val;
                array_retain(result.value.array_val);
                tmp_array(result.value.array_val);
            }
        }
        return result;
    }
    
    return result;
}

// Parser un terme (multiplication, division, modulo)
ExprResult parse_term() {
    ExprResult left = parse_factor();
    
    while (current_token < token_count) {
        Token token = TOK(current_token);
        
        if (token.type == TOKEN_MULT || token.type == TOKEN_DIV || token.type == TOKEN_MOD) {
            TokenType op = token.type;
            current_token++;
            ExprResult right = parse_factor();
            if (left.type == VAR_STRING || right.type == VAR_STRING || left.is_array || right.is_array) {
                print_error("Opération invalide sur une chaîne ou un tableau", token.line);
                exit(1);
            }
            
            // Promotion de type
            if (left.type == VAR_FLOAT || right.type == VAR_FLOAT) {
                float left_val = (left.type == VAR_FLOAT) ? left.value.float_val : (float)left.value.int_val;
                float right_val = (right.type == VAR_FLOAT) ? right.value.float_val : (float)right.value.int_val;
                
                left.type = VAR_FLOAT;
                if (op == TOKEN_MULT) {
                    left.value.float_val = left_val * right_val;
                } else if (op == TOKEN_DIV) {
                    if (right_val != 0) {
                        left.value.float_val = left_val / right_val;
                    } else {
                        print_error("Division par zéro - Arrêt du programme", TOK(current_token-1).line);
                        exit(1);
                    }
                }
            } else {
                if (op == TOKEN_MULT) {
                    left.value.int_val = left.value.int_val * right.value.int_val;
                } else if (op == TOKEN_DIV) {
                    if (right.value.int_val != 0) {
                        left.value.int_val = right.value.int_val == -1
                            ? (int)(0u - (unsigned)left.value.int_val)
                            : left.value.int_val / right.value.int_val;
                    } else {
                        print_error("Division par zéro - Arrêt du programme", TOK(current_token-1).line);
                        exit(1);
                    }
                } else if (op == TOKEN_MOD) {
                    if (right.value.int_val != 0) {
                        left.value.int_val = right.value.int_val == -1
                            ? 0 : left.value.int_val % right.value.int_val;
                    } else {
                        print_error("Modulo par zéro - Arrêt du programme", TOK(current_token-1).line);
                        exit(1);
                    }
                }
            }
        } else {
            break;
        }
    }
    
    return left;
}

// Évaluer une expression arithmétique (addition, soustraction, concaténation)
ExprResult evaluate_expression() {
    ExprResult left = parse_term();
    
    while (current_token < token_count) {
        Token token = TOK(current_token);
        
        if (token.type == TOKEN_PLUS || token.type == TOKEN_MINUS) {
            TokenType op = token.type;
            current_token++;
            ExprResult right = parse_term();
            
            if (left.is_array || right.is_array ||
                (op == TOKEN_MINUS && (left.type == VAR_STRING || right.type == VAR_STRING))) {
                print_error("Opération invalide sur une chaîne ou un tableau", token.line);
                exit(1);
            }

            // Concaténation de chaînes avec +
            if (op == TOKEN_PLUS && (left.type == VAR_STRING || right.type == VAR_STRING)) {
                char *left_str = value_to_string(left);
                char *right_str = value_to_string(right);
                char *result_str = concat_strings(left_str, right_str);
                
                // Libérer les chaînes temporaires
                free(left_str);
                free(right_str);
                
                left.type = VAR_STRING;
                left.value.str_val = tmp_str(result_str);
                left.is_array = 0;
            }
            // Arithmétique normale
            else if (left.type == VAR_FLOAT || right.type == VAR_FLOAT) {
                float left_val = (left.type == VAR_FLOAT) ? left.value.float_val : (float)left.value.int_val;
                float right_val = (right.type == VAR_FLOAT) ? right.value.float_val : (float)right.value.int_val;
                
                left.type = VAR_FLOAT;
                if (op == TOKEN_PLUS) {
                    left.value.float_val = left_val + right_val;
                } else {
                    left.value.float_val = left_val - right_val;
                }
            } else {
                if (op == TOKEN_PLUS) {
                    left.value.int_val = left.value.int_val + right.value.int_val;
                } else {
                    left.value.int_val = left.value.int_val - right.value.int_val;
                }
            }
        } else {
            break;
        }
    }
    
    return left;
}

// Évaluer une comparaison
ExprResult evaluate_comparison() {
    ExprResult left = evaluate_expression();
    
    Token token = TOK(current_token);
    if (token.type == TOKEN_EQ || token.type == TOKEN_NEQ ||
        token.type == TOKEN_LT || token.type == TOKEN_GT ||
        token.type == TOKEN_LTE || token.type == TOKEN_GTE) {
        
        TokenType op = token.type;
        current_token++;
        ExprResult right = evaluate_expression();
        
        ExprResult result;
        memset(&result, 0, sizeof(result));
        result.type = VAR_INT;
        
        // Comparaison de chaînes (seulement == et !=)
        if (left.type == VAR_STRING && right.type == VAR_STRING) {
            if (op == TOKEN_EQ) {
                result.value.int_val = (strcmp(left.value.str_val, right.value.str_val) == 0);
            } else if (op == TOKEN_NEQ) {
                result.value.int_val = (strcmp(left.value.str_val, right.value.str_val) != 0);
            } else {
                print_error("Opérateur non supporté pour les chaînes", token.line);
                result.value.int_val = 0;
            }
        }
        // Comparaison numérique
        else {
            float left_val = (left.type == VAR_FLOAT) ? left.value.float_val : (float)left.value.int_val;
            float right_val = (right.type == VAR_FLOAT) ? right.value.float_val : (float)right.value.int_val;
            
            switch (op) {
                case TOKEN_EQ:  result.value.int_val = (left_val == right_val); break;
                case TOKEN_NEQ: result.value.int_val = (left_val != right_val); break;
                case TOKEN_LT:  result.value.int_val = (left_val < right_val); break;
                case TOKEN_GT:  result.value.int_val = (left_val > right_val); break;
                case TOKEN_LTE: result.value.int_val = (left_val <= right_val); break;
                case TOKEN_GTE: result.value.int_val = (left_val >= right_val); break;
                default: result.value.int_val = 0;
            }
        }
        
        return result;
    }
    
    return left;
}

// Évaluer une expression logique
ExprResult evaluate_logical() {
    ExprResult left = evaluate_comparison();
    
    while (current_token < token_count) {
        Token token = TOK(current_token);
        
        if (token.type == TOKEN_AND || token.type == TOKEN_OR) {
            TokenType op = token.type;
            current_token++;
            ExprResult right = evaluate_comparison();
            
            ExprResult result;
            memset(&result, 0, sizeof(result));
            result.type = VAR_INT;
            
            if (op == TOKEN_AND) {
                result.value.int_val = is_true(left) && is_true(right);
            } else { // TOKEN_OR
                result.value.int_val = is_true(left) || is_true(right);
            }
            
            left = result;
        } else {
            break;
        }
    }
    
    return left;
}
