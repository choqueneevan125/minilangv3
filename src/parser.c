#include "../include/minilang.h"

// Forward declarations
void parse_statement();
void parse_block();

// ============================================================================
// UTILITAIRES POUR CHAÎNES
// ============================================================================

// Convertir une valeur en chaîne
char *value_to_string(ExprResult result) {
    static char buffer[256];
    
    switch (result.type) {
        case VAR_INT:
            snprintf(buffer, sizeof(buffer), "%d", result.value.int_val);
            return strdup(buffer);
        case VAR_BOOL:
            return strdup(result.value.int_val ? "true" : "false");
        case VAR_FLOAT:
            snprintf(buffer, sizeof(buffer), "%g", result.value.float_val);
            return strdup(buffer);
        case VAR_STRING:
            return result.value.str_val ? strdup(result.value.str_val) : strdup("");
        default:
            return strdup("");
    }
}

// Concaténer deux chaînes
char *concat_strings(const char *s1, const char *s2) {
    if (s1 == NULL) s1 = "";
    if (s2 == NULL) s2 = "";
    
    size_t len1 = strlen(s1);
    size_t len2 = strlen(s2);
    char *result = malloc(len1 + len2 + 1);
    
    strcpy(result, s1);
    strcat(result, s2);
    
    return result;
}

// Lire une ligne depuis stdin
char *read_input() {
    char buffer[1024];
    if (fgets(buffer, sizeof(buffer), stdin) != NULL) {
        // Supprimer le \n final
        size_t len = strlen(buffer);
        if (len > 0 && buffer[len - 1] == '\n') {
            buffer[len - 1] = '\0';
        }
        return strdup(buffer);
    }
    return strdup("");
}

// ============================================================================
// APPEL DE FONCTION
// ============================================================================

static void skip_call(void) {
    current_token++;
    if (TOK(current_token).type != TOKEN_LPAREN) return;
    int depth = 0;
    do {
        if (TOK(current_token).type == TOKEN_LPAREN) depth++;
        if (TOK(current_token).type == TOKEN_RPAREN) depth--;
        current_token++;
    } while (depth > 0 && current_token < token_count);
}

ExprResult call_function(const char *func_name) {
    ExprResult result;
    memset(&result, 0, sizeof(result));
    result.type = VAR_VOID;
    result.value.int_val = 0;
    
    Function *func = find_function(func_name);
    if (func == NULL) {
        print_error("Fonction non définie", TOK(current_token).line);
        skip_call();
        return result;
    }
    
    current_token++; // Passer le nom de la fonction
    
    if (TOK(current_token).type != TOKEN_LPAREN) {
        print_error("'(' attendu après le nom de fonction", TOK(current_token).line);
        return result;
    }
    current_token++;
    
    if (func->native) {
        return call_native(func);
    }
    
    // Arguments évalués dans le scope de l'appelant, liés ensuite
    Variable *args = NULL;
    
    // Évaluer et assigner les arguments
    Param *param = func->params;
    int arg_count = 0;
    
    while (TOK(current_token).type != TOKEN_RPAREN && param != NULL) {
        // Si le paramètre est un tableau, on doit passer le nom de la variable
        if (param->is_array) {
            // Pour un tableau, on attend un nom de variable (tableau)
            if (TOK(current_token).type != TOKEN_IDENTIFIER) {
                print_error("Nom de tableau attendu comme argument", TOK(current_token).line);
                break;
            }
            
            char *array_name = TOK(current_token).value;
            Variable *array_var = find_variable(array_name);
            current_token++;
            
            if (array_var == NULL || array_var->type != VAR_ARRAY) {
                print_error("Tableau attendu comme argument", TOK(current_token-1).line);
                break;
            }
            
            // Vérifier que le type d'éléments correspond
            if (array_var->value.array_val.elem_type != param->type) {
                char error_msg[256];
                snprintf(error_msg, sizeof(error_msg), 
                        "Type de tableau incompatible (attendu: %s, reçu: %s)",
                        param->type == VAR_INT ? "int[]" : 
                        param->type == VAR_FLOAT ? "float[]" : "str[]",
                        array_var->value.array_val.elem_type == VAR_INT ? "int[]" :
                        array_var->value.array_val.elem_type == VAR_FLOAT ? "float[]" : "str[]");
                print_error(error_msg, TOK(current_token-1).line);
                break;
            }
            
            // Créer une variable tableau dans le scope de la fonction
            // qui pointe vers le même tableau (passage par référence)
            Variable *param_var = malloc(sizeof(Variable));
            param_var->name = strdup(param->name);
            param_var->type = VAR_ARRAY;
            param_var->value.array_val = array_var->value.array_val;  // Référence !
            
            array_retain(param_var->value.array_val);
            param_var->next = args;
            args = param_var;
        } else {
            // Comportement normal pour les types simples
            ExprResult arg_value = evaluate_logical();
            
            Variable *var = calloc(1, sizeof(Variable));
            var->name = strdup(param->name);
            var->type = param->type;
            if (param->type == VAR_INT) {
                var->value.int_val = (arg_value.type == VAR_FLOAT) ?
                    (int)arg_value.value.float_val : arg_value.value.int_val;
            } else if (param->type == VAR_FLOAT) {
                var->value.float_val = (arg_value.type == VAR_INT) ?
                    (float)arg_value.value.int_val : arg_value.value.float_val;
            } else if (param->type == VAR_STRING) {
                if (arg_value.type == VAR_STRING && arg_value.value.str_val != NULL) {
                    var->value.str_val = strdup(arg_value.value.str_val);
                }
            } else if (param->type == VAR_BOOL) {
                var->value.int_val = is_true(arg_value) ? 1 : 0;
            }
            var->next = args;
            args = var;
        }
        
        arg_count++;
        param = param->next;
        
        if (TOK(current_token).type == TOKEN_COMMA) {
            current_token++;
        }
    }
    
    if (TOK(current_token).type == TOKEN_RPAREN) {
        current_token++;
    }
    
    // Vérifier le nombre d'arguments
    if (arg_count != func->param_count) {
        print_error("Nombre d'arguments incorrect", TOK(current_token-1).line);
        while (args) {
            Variable *next = args->next;
            free_variable(args);
            args = next;
        }
        return result;
    }
    
    push_scope();
    current_scope->vars = args;
    
    // Sauvegarder la position actuelle ET les tokens
    int saved_position = current_token;
    Token *saved_tokens = tokens;
    int saved_token_count = token_count;
    
    // Sauvegarder et définir la fonction courante
    Function *saved_function = current_function;
    current_function = func;
    
    // Restaurer les tokens source de la fonction
    tokens = func->source_tokens;
    token_count = func->source_token_count;
    
    // Exécuter le corps de la fonction
    current_token = func->body_start;
    return_value.has_return = false;
    
    parse_block();
    
    // Restaurer la fonction précédente
    current_function = saved_function;
    
    // La valeur de retour passe de return_value à la pile de l'appelant
    if (return_value.has_return) {
        result = return_value.value;
        if (result.is_array) tmp_array(result.value.array_val);
        else if (result.type == VAR_STRING) tmp_str(result.value.str_val);
        memset(&return_value, 0, sizeof(return_value));
    } else {
        result.type = func->return_type;
        result.is_array = func->is_array_return;
        if (result.is_array) {
            result.type = VAR_ARRAY;
            result.value.array_val.elem_type = func->return_type;
        }
        if (result.type == VAR_STRING && !result.is_array) {
            result.value.str_val = tmp_str(strdup(""));
        }
    }
    control_flow.break_flag = false;
    control_flow.continue_flag = false;
    
    // Restaurer les tokens et la position
    tokens = saved_tokens;
    token_count = saved_token_count;
    current_token = saved_position;
    
    // Nettoyer le scope
    pop_scope();
    
    return result;
}

// ============================================================================
// DÉCLARATION DE FONCTION
// ============================================================================

void parse_function_declaration() {
    current_token++; // Passer 'func'
    
    // Type de retour
    VarType return_type = VAR_VOID;
    int is_array_return = 0;
    
    if (TOK(current_token).type == TOKEN_VOID) {
        return_type = VAR_VOID;
        current_token++;
    } else if (TOK(current_token).type == TOKEN_INT) {
        return_type = VAR_INT;
        current_token++;
    } else if (TOK(current_token).type == TOKEN_FLOAT) {
        return_type = VAR_FLOAT;
        current_token++;
    } else if (TOK(current_token).type == TOKEN_STR) {
        return_type = VAR_STRING;
        current_token++;
    } else if (TOK(current_token).type == TOKEN_BOOL) {
        return_type = VAR_BOOL;
        current_token++;
    }
    
    // Vérifier si c'est un tableau en retour : type[]
    if (TOK(current_token).type == TOKEN_LBRACKET) {
        current_token++;
        if (TOK(current_token).type == TOKEN_RBRACKET) {
            current_token++;
            is_array_return = 1;
        } else {
            print_error("']' attendu pour type de retour tableau", TOK(current_token).line);
            return;
        }
    }
    
    // Nom de la fonction
    if (TOK(current_token).type != TOKEN_IDENTIFIER) {
        print_error("Nom de fonction attendu", TOK(current_token).line);
        return;
    }
    
    char *func_name = strdup(TOK(current_token).value);
    current_token++;
    
    // Créer la fonction
    Function *func = calloc(1, sizeof(Function));
    func->name = func_name;
    func->return_type = return_type;
    func->is_array_return = is_array_return;
    func->params = NULL;
    func->param_count = 0;
    
    // Paramètres
    if (TOK(current_token).type != TOKEN_LPAREN) {
        print_error("'(' attendu après le nom de fonction", TOK(current_token).line);
        free_function(func);
        return;
    }
    current_token++;
    
    Param *last_param = NULL;
    
    while (TOK(current_token).type != TOKEN_RPAREN) {
        // Type du paramètre
        VarType param_type = VAR_INT;
        if (TOK(current_token).type == TOKEN_INT) {
            param_type = VAR_INT;
        } else if (TOK(current_token).type == TOKEN_FLOAT) {
            param_type = VAR_FLOAT;
        } else if (TOK(current_token).type == TOKEN_STR) {
            param_type = VAR_STRING;
        } else if (TOK(current_token).type == TOKEN_BOOL) {
            param_type = VAR_BOOL;
        } else {
            print_error("Type de paramètre attendu", TOK(current_token).line);
            break;
        }
        current_token++;
        
        // Nom du paramètre
        if (TOK(current_token).type != TOKEN_IDENTIFIER) {
            print_error("Nom de paramètre attendu", TOK(current_token).line);
            break;
        }
        
        Param *param = malloc(sizeof(Param));
        param->name = strdup(TOK(current_token).value);
        param->type = param_type;
        param->is_array = 0;  // Par défaut, pas un tableau
        param->next = NULL;
        
        current_token++;
        
        // Vérifier si c'est un tableau : []
        if (TOK(current_token).type == TOKEN_LBRACKET) {
            current_token++;
            if (TOK(current_token).type == TOKEN_RBRACKET) {
                current_token++;
                param->is_array = 1;  // C'est un tableau
            } else {
                print_error("']' attendu pour tableau en paramètre", TOK(current_token).line);
            }
        }
        
        if (last_param == NULL) {
            func->params = param;
        } else {
            last_param->next = param;
        }
        last_param = param;
        func->param_count++;
        
        if (TOK(current_token).type == TOKEN_COMMA) {
            current_token++;
        }
    }
    
    if (TOK(current_token).type == TOKEN_RPAREN) {
        current_token++;
    }
    
    // Corps de la fonction
    if (TOK(current_token).type != TOKEN_LBRACE) {
        print_error("'{' attendu pour le corps de fonction", TOK(current_token).line);
        free_function(func);
        return;
    }
    
    func->body_start = current_token;
    func->source_tokens = tokens;           // Sauvegarder les tokens source
    func->source_token_count = token_count; // Sauvegarder le count
    
    // Sauter le corps pour l'enregistrer
    int brace_count = 1;
    current_token++;
    while (current_token < token_count && brace_count > 0) {
        if (TOK(current_token).type == TOKEN_LBRACE) brace_count++;
        if (TOK(current_token).type == TOKEN_RBRACE) brace_count--;
        current_token++;
    }
    
    func->body_end = current_token;
    
    // Ajouter la fonction
    add_function(func);
}

// ============================================================================
// PARSER DE BLOCS
// ============================================================================

void parse_block() {
    if (TOK(current_token).type == TOKEN_LBRACE) {
        current_token++;
    }
    
    push_scope();
    
    while (current_token < token_count && 
           TOK(current_token).type != TOKEN_RBRACE && 
           TOK(current_token).type != TOKEN_EOF &&
           !return_value.has_return &&
           !control_flow.break_flag &&
           !control_flow.continue_flag) {
        parse_statement();
    }
    
    pop_scope();
    
    if (TOK(current_token).type == TOKEN_RBRACE) {
        current_token++;
    }
}

// ============================================================================
// PARSER D'INSTRUCTIONS
// ============================================================================

static void statement_inner(void);

void parse_statement() {
    stack_check(TOK(current_token).line);
    int mark = tmp_mark();
    statement_inner();
    tmp_release(mark);
}

static void statement_inner(void) {
    Token token = TOK(current_token);
    
    // Import
    if (token.type == TOKEN_IMPORT) {
        current_token++;
        
        // import nom;  ou  import "chemin";
        if (TOK(current_token).type != TOKEN_STRING &&
            !isalpha((unsigned char)TOK(current_token).value[0])) {
            print_error("Nom de module ou chemin attendu apres import", token.line);
            return;
        }
        
        char *filepath = TOK(current_token).value;
        current_token++;
        
        if (TOK(current_token).type == TOKEN_SEMICOLON) {
            current_token++;
        }
        
        process_import(filepath);
        return;
    }
    
    // Return
    if (token.type == TOKEN_RETURN) {
        current_token++;
        
        clear_return_value();
        if (TOK(current_token).type != TOKEN_SEMICOLON) {
            ExprResult value = evaluate_logical();
            
            // Vérifier la cohérence du type de retour
            if (current_function != NULL) {
                // Vérifier si la fonction attend un tableau
                if (current_function->is_array_return) {
                    if (!value.is_array) {
                        char error_msg[256];
                        const char *expected = (current_function->return_type == VAR_INT) ? "int[]" :
                                              (current_function->return_type == VAR_FLOAT) ? "float[]" :
                                              (current_function->return_type == VAR_STRING) ? "str[]" : "tableau";
                        snprintf(error_msg, sizeof(error_msg),
                                "La fonction doit retourner %s, pas un type simple", expected);
                        print_error(error_msg, token.line);
                        return;
                    }
                    // Vérifier le type d'éléments
                    if (value.value.array_val.elem_type != current_function->return_type) {
                        char error_msg[256];
                        const char *expected = (current_function->return_type == VAR_INT) ? "int[]" :
                                              (current_function->return_type == VAR_FLOAT) ? "float[]" :
                                              (current_function->return_type == VAR_STRING) ? "str[]" : "tableau";
                        const char *got = (value.value.array_val.elem_type == VAR_INT) ? "int[]" :
                                         (value.value.array_val.elem_type == VAR_FLOAT) ? "float[]" :
                                         (value.value.array_val.elem_type == VAR_STRING) ? "str[]" : "tableau";
                        snprintf(error_msg, sizeof(error_msg),
                                "Type de retour incompatible (attendu: %s, recu: %s)",
                                expected, got);
                        print_error(error_msg, token.line);
                        return;
                    }
                } else {
                    // La fonction attend un type simple
                    if (value.is_array) {
                        const char *func_type = (current_function->return_type == VAR_INT) ? "int" :
                                               (current_function->return_type == VAR_FLOAT) ? "float" :
                                               (current_function->return_type == VAR_STRING) ? "str" :
                                               (current_function->return_type == VAR_BOOL) ? "bool" : "void";
                        char error_msg[256];
                        snprintf(error_msg, sizeof(error_msg),
                                "La fonction doit retourner %s, pas un tableau", func_type);
                        print_error(error_msg, token.line);
                        return;
                    }
                }
            }
            // return_value possède sa propre copie / référence
            if (value.is_array) array_retain(value.value.array_val);
            else if (value.type == VAR_STRING) value.value.str_val = strdup(value.value.str_val ? value.value.str_val : "");
            return_value.value = value;
        }
        
        return_value.has_return = true;
        
        if (TOK(current_token).type == TOKEN_SEMICOLON) {
            current_token++;
        }
        return;
    }
    
    // Break
    if (token.type == TOKEN_BREAK) {
        control_flow.break_flag = true;
        current_token++;
        if (TOK(current_token).type == TOKEN_SEMICOLON) {
            current_token++;
        }
        return;
    }
    
    // Continue
    if (token.type == TOKEN_CONTINUE) {
        control_flow.continue_flag = true;
        current_token++;
        if (TOK(current_token).type == TOKEN_SEMICOLON) {
            current_token++;
        }
        return;
    }
    
    // Déclaration de fonction
    if (token.type == TOKEN_FUNC) {
        parse_function_declaration();
        return;
    }
    
    // Déclaration de variable
    if (token.type == TOKEN_INT || token.type == TOKEN_FLOAT || token.type == TOKEN_STR || token.type == TOKEN_BOOL) {
        VarType type = (token.type == TOKEN_INT) ? VAR_INT : 
                      (token.type == TOKEN_FLOAT) ? VAR_FLOAT :
                      (token.type == TOKEN_BOOL) ? VAR_BOOL : VAR_STRING;
        current_token++;
        
        // Vérifier si c'est un tableau : type[]
        int is_array_decl = 0;
        if (TOK(current_token).type == TOKEN_LBRACKET) {
            current_token++;
            if (TOK(current_token).type == TOKEN_RBRACKET) {
                current_token++;
                is_array_decl = 1;
            } else {
                print_error("']' attendu pour type tableau", token.line);
                return;
            }
        }
        
        if (TOK(current_token).type != TOKEN_IDENTIFIER) {
            print_error("Nom de variable attendu", token.line);
            return;
        }
        
        char *var_name = TOK(current_token).value;
        current_token++;
        
        // Si c'était int[] nom (sans taille), on attend une affectation
        if (is_array_decl) {
            if (TOK(current_token).type != TOKEN_ASSIGN) {
                print_error("= attendu pour affecter le tableau", token.line);
                return;
            }
            current_token++;
            
            // Évaluer l'expression (devrait retourner un tableau)
            ExprResult result = evaluate_logical();
            
            if (!result.is_array) {
                print_error("Expression retournant un tableau attendue", token.line);
                return;
            }
            
            // Vérifier que le type d'éléments correspond
            if (result.value.array_val.elem_type != type) {
                char error_msg[256];
                const char *expected = (type == VAR_INT) ? "int[]" :
                                      (type == VAR_FLOAT) ? "float[]" :
                                      (type == VAR_STRING) ? "str[]" : "tableau";
                const char *got = (result.value.array_val.elem_type == VAR_INT) ? "int[]" :
                                 (result.value.array_val.elem_type == VAR_FLOAT) ? "float[]" :
                                 (result.value.array_val.elem_type == VAR_STRING) ? "str[]" : "tableau";
                snprintf(error_msg, sizeof(error_msg),
                        "Type de tableau incompatible (attendu: %s, recu: %s)",
                        expected, got);
                print_error(error_msg, token.line);
                return;
            }
            
            // Créer la variable tableau
            Variable *var = malloc(sizeof(Variable));
            var->name = strdup(var_name);
            var->type = VAR_ARRAY;
            var->value.array_val = result.value.array_val;
            array_retain(var->value.array_val);
            
            if (current_scope != NULL) {
                var->next = current_scope->vars;
                current_scope->vars = var;
            } else {
                var->next = variables;
                variables = var;
            }
            
            if (TOK(current_token).type == TOKEN_SEMICOLON) {
                current_token++;
            }
            return;
        }
        
        // Déclaration de tableau avec taille : int nom[size]
        if (TOK(current_token).type == TOKEN_LBRACKET) {
            current_token++;
            ExprResult size = evaluate_expression();
            if (TOK(current_token).type == TOKEN_RBRACKET) {
                current_token++;
            }
            
            // Vérifier qu'il n'y a pas de deuxième dimension
            if (TOK(current_token).type == TOKEN_LBRACKET) {
                print_error("Tableaux multidimensionnels non supportes", token.line);
                return;
            }
            
            // Valider la taille du tableau
            int array_size = (size.type == VAR_FLOAT) ? (int)size.value.float_val : size.value.int_val;
            if (array_size <= 0) {
                char error_msg[256];
                snprintf(error_msg, sizeof(error_msg), 
                        "Taille de tableau invalide: %d (doit être > 0)", array_size);
                print_error(error_msg, token.line);
                return;
            }
            
            if (array_size > MAX_ARRAY_SIZE) {
                print_error("Tableau trop grand - Arrêt du programme", token.line);
                exit(1);
            }
            
            Variable *var = malloc(sizeof(Variable));
            var->name = strdup(var_name);
            var->type = VAR_ARRAY;
            var->value.array_val = array_new(array_size, type);
            
            var->next = current_scope->vars;
            current_scope->vars = var;
        } else {
            Variable *before = find_variable(var_name);
            add_variable(var_name, type);
            Variable *added = find_variable(var_name);
            
            if (TOK(current_token).type == TOKEN_ASSIGN) {
                current_token++;
                Variable *var = added;
                
                // Toujours évaluer avec evaluate_logical pour supporter concaténation
                ExprResult result = evaluate_logical();
                // Redéclaration avec un autre type : la variable existante reste intacte
                if (added == before && added->type != type) {
                    if (TOK(current_token).type == TOKEN_SEMICOLON) current_token++;
                    return;
                }
                
                if (added == before && type == VAR_STRING) {
                    free(var->value.str_val);
                    var->value.str_val = NULL;
                }
                
                if (type == VAR_INT) {
                    if (result.type == VAR_FLOAT) {
                        var->value.int_val = (int)result.value.float_val;
                    } else if (result.type == VAR_STRING) {
                        var->value.int_val = atoi(result.value.str_val);
                    } else {
                        var->value.int_val = result.value.int_val;
                    }
                } else if (type == VAR_FLOAT) {
                    if (result.type == VAR_INT) {
                        var->value.float_val = (float)result.value.int_val;
                    } else if (result.type == VAR_STRING) {
                        var->value.float_val = atof(result.value.str_val);
                    } else {
                        var->value.float_val = result.value.float_val;
                    }
                } else if (type == VAR_BOOL) {
                    if (result.type == VAR_STRING) {
                        var->value.int_val = (strcmp(result.value.str_val, "true") == 0 || 
                                             strcmp(result.value.str_val, "1") == 0) ? 1 : 0;
                    } else {
                        var->value.int_val = is_true(result) ? 1 : 0;
                    }
                } else if (type == VAR_STRING) {
                    if (result.type == VAR_STRING) {
                        var->value.str_val = strdup(result.value.str_val ? result.value.str_val : "");
                    } else {
                        // Convertir autres types en string
                        char *str_val = value_to_string(result);
                        var->value.str_val = str_val;
                    }
                }
                
                // Si le résultat est un tableau (retourné par fonction)
                if (result.is_array) {
                    if (var->type != VAR_ARRAY) {
                        print_error("Impossible d'affecter un tableau a une variable simple (utilisez type[])", token.line);
                        return;
                    }
                    // Vérifier le type d'éléments
                    if (var->value.array_val.elem_type != result.value.array_val.elem_type) {
                        char error_msg[256];
                        const char *expected = (var->value.array_val.elem_type == VAR_INT) ? "int[]" :
                                              (var->value.array_val.elem_type == VAR_FLOAT) ? "float[]" :
                                              (var->value.array_val.elem_type == VAR_STRING) ? "str[]" : "tableau";
                        const char *got = (result.value.array_val.elem_type == VAR_INT) ? "int[]" :
                                         (result.value.array_val.elem_type == VAR_FLOAT) ? "float[]" :
                                         (result.value.array_val.elem_type == VAR_STRING) ? "str[]" : "tableau";
                        snprintf(error_msg, sizeof(error_msg),
                                "Type de tableau incompatible (attendu: %s, recu: %s)",
                                expected, got);
                        print_error(error_msg, token.line);
                        return;
                    }
                    array_retain(result.value.array_val);
                    array_release(var->value.array_val);
                    var->value.array_val = result.value.array_val;
                }
            }
        }
        
        if (TOK(current_token).type == TOKEN_SEMICOLON) {
            current_token++;
        }
    }
    // Assignation ou appel de fonction
    else if (token.type == TOKEN_IDENTIFIER) {
        char *name = token.value;
        current_token++;
        
        // Appel de fonction (sans récupération de valeur)
        if (TOK(current_token).type == TOKEN_LPAREN) {
            current_token--;
            call_function(name);
            if (TOK(current_token).type == TOKEN_SEMICOLON) {
                current_token++;
            }
            return;
        }
        
        // Assignation tableau
        if (TOK(current_token).type == TOKEN_LBRACKET) {
            current_token++;
            ExprResult index = evaluate_expression();
            if (TOK(current_token).type == TOKEN_RBRACKET) {
                current_token++;
            }
            
            if (TOK(current_token).type == TOKEN_ASSIGN ||
                TOK(current_token).type == TOKEN_PLUS_ASSIGN ||
                TOK(current_token).type == TOKEN_MINUS_ASSIGN ||
                TOK(current_token).type == TOKEN_MULT_ASSIGN ||
                TOK(current_token).type == TOKEN_DIV_ASSIGN) {
                
                TokenType assign_op = TOK(current_token).type;
                current_token++;
                ExprResult value = evaluate_logical();
                
                Variable *var = find_variable(name);
                if (var != NULL && var->type == VAR_ARRAY) {
                    int idx = index.value.int_val;
                    
                    // Validation stricte des bornes
                    if (idx < 0 || idx >= var->value.array_val.size) {
                        char error_msg[256];
                        snprintf(error_msg, sizeof(error_msg), 
                                "Index tableau hors limites: %d (taille: %d)", 
                                idx, var->value.array_val.size);
                        print_error(error_msg, token.line);
                        return;
                    }
                    
                    if (idx >= 0 && idx < var->value.array_val.size) {
                        if (var->value.array_val.elem_type == VAR_INT) {
                            int result_val = (value.type == VAR_FLOAT) ? 
                                (int)value.value.float_val : value.value.int_val;
                            
                            if (assign_op == TOKEN_ASSIGN) {
                                var->value.array_val.int_array[idx] = result_val;
                            } else if (assign_op == TOKEN_PLUS_ASSIGN) {
                                var->value.array_val.int_array[idx] += result_val;
                            } else if (assign_op == TOKEN_MINUS_ASSIGN) {
                                var->value.array_val.int_array[idx] -= result_val;
                            } else if (assign_op == TOKEN_MULT_ASSIGN) {
                                var->value.array_val.int_array[idx] *= result_val;
                            } else if (assign_op == TOKEN_DIV_ASSIGN) {
                                if (result_val != 0) {
                                    var->value.array_val.int_array[idx] /= result_val;
                                } else {
                                    print_error("Division par zéro - Arrêt du programme", token.line);
                                    exit(1);
                                }
                            }
                        } else if (var->value.array_val.elem_type == VAR_FLOAT) {
                            float result_val = (value.type == VAR_INT) ? 
                                (float)value.value.int_val : value.value.float_val;
                            
                            if (assign_op == TOKEN_ASSIGN) {
                                var->value.array_val.float_array[idx] = result_val;
                            } else if (assign_op == TOKEN_PLUS_ASSIGN) {
                                var->value.array_val.float_array[idx] += result_val;
                            } else if (assign_op == TOKEN_MINUS_ASSIGN) {
                                var->value.array_val.float_array[idx] -= result_val;
                            } else if (assign_op == TOKEN_MULT_ASSIGN) {
                                var->value.array_val.float_array[idx] *= result_val;
                            } else if (assign_op == TOKEN_DIV_ASSIGN) {
                                if (result_val != 0.0) {
                                    var->value.array_val.float_array[idx] /= result_val;
                                } else {
                                    print_error("Division par zéro - Arrêt du programme", token.line);
                                    exit(1);
                                }
                            }
                        } else if (var->value.array_val.elem_type == VAR_STRING) {
                            // Assignation pour tableaux de chaînes
                            if (assign_op == TOKEN_ASSIGN) {
                                // Libérer l'ancienne chaîne si elle existe
                                if (var->value.array_val.str_array[idx] != NULL) {
                                    free(var->value.array_val.str_array[idx]);
                                }
                                
                                // Assigner la nouvelle chaîne
                                if (value.type == VAR_STRING) {
                                    var->value.array_val.str_array[idx] = strdup(value.value.str_val);
                                } else {
                                    // Convertir autre type en string
                                    char *str_val = value_to_string(value);
                                    var->value.array_val.str_array[idx] = str_val;
                                }
                            }
                            // Les opérateurs composés ne sont pas supportés pour les chaînes
                        }
                    }
                }
            }
        }
        // Assignation normale
        else if (TOK(current_token).type == TOKEN_ASSIGN ||
                 TOK(current_token).type == TOKEN_PLUS_ASSIGN ||
                 TOK(current_token).type == TOKEN_MINUS_ASSIGN ||
                 TOK(current_token).type == TOKEN_MULT_ASSIGN ||
                 TOK(current_token).type == TOKEN_DIV_ASSIGN) {
            
            TokenType assign_op = TOK(current_token).type;
            current_token++;
            Variable *var = find_variable(name);
            
            if (var == NULL) {
                char error_msg[256];
                snprintf(error_msg, sizeof(error_msg), "Variable '%s' non declaree", name);
                print_error(error_msg, token.line);
                return;
            }
            
            if (var != NULL) {
                // Gestion de input() (seulement pour =)
                if (assign_op == TOKEN_ASSIGN && TOK(current_token).type == TOKEN_INPUT) {
                    current_token++;
                    
                    if (TOK(current_token).type != TOKEN_LPAREN) {
                        print_error("'(' attendu après input", token.line);
                        return;
                    }
                    current_token++;
                    
                    // Prompt optionnel
                    if (TOK(current_token).type == TOKEN_STRING) {
                        printf("%s", TOK(current_token).value);
                        fflush(stdout);
                        current_token++;
                    }
                    
                    if (TOK(current_token).type != TOKEN_RPAREN) {
                        print_error("')' attendu", token.line);
                        return;
                    }
                    current_token++;
                    
                    // Lire l'entrée
                    char *input_str = read_input();
                    
                    // Convertir selon le type
                    if (var->type == VAR_STRING) {
                        if (var->value.str_val != NULL) {
                            free(var->value.str_val);
                        }
                        var->value.str_val = input_str;
                    } else if (var->type == VAR_INT) {
                        var->value.int_val = atoi(input_str);
                        free(input_str);
                    } else if (var->type == VAR_FLOAT) {
                        var->value.float_val = atof(input_str);
                        free(input_str);
                    } else if (var->type == VAR_BOOL) {
                        var->value.int_val = (strcmp(input_str, "true") == 0 || 
                                             strcmp(input_str, "1") == 0) ? 1 : 0;
                        free(input_str);
                    } else {
                        free(input_str);
                    }
                }
                else {
                    ExprResult result = evaluate_logical();
                    
                    // Opérateurs composés (+=, -=, *=, /=)
                    if (assign_op != TOKEN_ASSIGN) {
                        if (var->type == VAR_INT) {
                            int current_val = var->value.int_val;
                            int result_val = (result.type == VAR_FLOAT) ? 
                                (int)result.value.float_val : result.value.int_val;
                            
                            if (assign_op == TOKEN_PLUS_ASSIGN) {
                                var->value.int_val = current_val + result_val;
                            } else if (assign_op == TOKEN_MINUS_ASSIGN) {
                                var->value.int_val = current_val - result_val;
                            } else if (assign_op == TOKEN_MULT_ASSIGN) {
                                var->value.int_val = current_val * result_val;
                            } else if (assign_op == TOKEN_DIV_ASSIGN) {
                                if (result_val != 0) {
                                    var->value.int_val = current_val / result_val;
                                } else {
                                    print_error("Division par zéro - Arrêt du programme", token.line);
                                    exit(1);
                                }
                            }
                        } else if (var->type == VAR_FLOAT) {
                            float current_val = var->value.float_val;
                            float result_val = (result.type == VAR_INT) ? 
                                (float)result.value.int_val : result.value.float_val;
                            
                            if (assign_op == TOKEN_PLUS_ASSIGN) {
                                var->value.float_val = current_val + result_val;
                            } else if (assign_op == TOKEN_MINUS_ASSIGN) {
                                var->value.float_val = current_val - result_val;
                            } else if (assign_op == TOKEN_MULT_ASSIGN) {
                                var->value.float_val = current_val * result_val;
                            } else if (assign_op == TOKEN_DIV_ASSIGN) {
                                if (result_val != 0.0) {
                                    var->value.float_val = current_val / result_val;
                                } else {
                                    print_error("Division par zéro - Arrêt du programme", token.line);
                                    exit(1);
                                }
                            }
                        } else if (var->type == VAR_STRING) {
                            // Support de += pour concaténation
                            if (assign_op == TOKEN_PLUS_ASSIGN) {
                                char *str_val = value_to_string(result);
                                if (var->value.str_val != NULL && str_val != NULL) {
                                    size_t new_len = strlen(var->value.str_val) + strlen(str_val) + 1;
                                    char *new_str = malloc(new_len);
                                    strcpy(new_str, var->value.str_val);
                                    strcat(new_str, str_val);
                                    free(var->value.str_val);
                                    var->value.str_val = new_str;
                                } else if (str_val != NULL) {
                                    var->value.str_val = strdup(str_val);
                                }
                                free(str_val);
                            } else {
                                print_error("Operateur non supporte pour les chaines (utilisez += pour concatener)", token.line);
                            }
                        }
                    }
                    // Assignation simple (=)
                    else {
                        if (var->type == VAR_INT) {
                            var->value.int_val = (result.type == VAR_FLOAT) ? 
                                (int)result.value.float_val : result.value.int_val;
                        } else if (var->type == VAR_FLOAT) {
                            var->value.float_val = (result.type == VAR_INT) ? 
                                (float)result.value.int_val : result.value.float_val;
                        } else if (var->type == VAR_STRING) {
                            char *copy = value_to_string(result);
                            free(var->value.str_val);
                            var->value.str_val = copy;
                        } else if (var->type == VAR_BOOL) {
                            var->value.int_val = is_true(result) ? 1 : 0;
                        } else if (var->type == VAR_ARRAY && result.is_array &&
                                   result.value.array_val.elem_type == var->value.array_val.elem_type) {
                            array_retain(result.value.array_val);
                            array_release(var->value.array_val);
                            var->value.array_val = result.value.array_val;
                        } else if (var->type == VAR_ARRAY) {
                            print_error("Affectation incompatible avec un tableau", token.line);
                        }
                    }
                }
            }
        }
        
        if (TOK(current_token).type == TOKEN_SEMICOLON) {
            current_token++;
        }
    }
    // Print
    else if (token.type == TOKEN_PRINT) {
        current_token++;
        
        if (TOK(current_token).type != TOKEN_LPAREN) {
            print_error("'(' attendu après print", token.line);
            return;
        }
        current_token++;
        
        // Toujours évaluer l'expression (même pour les chaînes simples)
        // Cela permet de gérer la concaténation
        ExprResult result = evaluate_logical();
        
        if (result.is_array) {
            print_error("Impossible d'afficher un tableau entier", token.line);
        } else if (result.type == VAR_INT) {
            printf("%d\n", result.value.int_val);
        } else if (result.type == VAR_FLOAT) {
            printf("%g\n", result.value.float_val);
        } else if (result.type == VAR_STRING) {
            printf("%s\n", result.value.str_val);
        } else if (result.type == VAR_BOOL) {
            printf("%s\n", result.value.int_val ? "true" : "false");
        }
        
        if (TOK(current_token).type != TOKEN_RPAREN) {
            print_error("')' attendu", token.line);
            return;
        }
        current_token++;
        
        if (TOK(current_token).type == TOKEN_SEMICOLON) {
            current_token++;
        }
    }
    // If
    else if (token.type == TOKEN_IF) {
        current_token++;
        
        if (TOK(current_token).type != TOKEN_LPAREN) {
            print_error("'(' attendu après if", token.line);
            return;
        }
        current_token++;
        
        ExprResult condition = evaluate_logical();
        
        if (TOK(current_token).type != TOKEN_RPAREN) {
            print_error("')' attendu", token.line);
            return;
        }
        current_token++;
        
        int then_pos = current_token;
        
        // Sauter le bloc then
        int brace_count = 0;
        int else_pos = -1;
        int temp_token = current_token;
        
        if (TOK(temp_token).type == TOKEN_LBRACE) {
            brace_count = 1;
            temp_token++;
            while (temp_token < token_count && brace_count > 0) {
                if (TOK(temp_token).type == TOKEN_LBRACE) brace_count++;
                if (TOK(temp_token).type == TOKEN_RBRACE) brace_count--;
                temp_token++;
            }
        } else {
            while (temp_token < token_count && TOK(temp_token).type != TOKEN_SEMICOLON) {
                temp_token++;
            }
            temp_token++;
        }
        
        if (TOK(temp_token).type == TOKEN_ELSE) {
            else_pos = temp_token + 1;
        }
        
        if (is_true(condition)) {
            current_token = then_pos;
            if (TOK(current_token).type == TOKEN_LBRACE) {
                parse_block();
            } else {
                parse_statement();
            }
            
            // Sauter complètement le bloc else (y compris else if)
            if (else_pos != -1) {
                current_token = else_pos;
                
                // Si c'est un "else if", sauter tout le if qui suit
                if (TOK(current_token).type == TOKEN_IF) {
                    // Sauter récursivement tout le bloc if/else if/else
                    current_token++; // Sauter TOKEN_IF
                    
                    // Sauter la condition (...)
                    if (TOK(current_token).type == TOKEN_LPAREN) {
                        int paren_depth = 1;
                        current_token++;
                        while (current_token < token_count && paren_depth > 0) {
                            if (TOK(current_token).type == TOKEN_LPAREN) paren_depth++;
                            if (TOK(current_token).type == TOKEN_RPAREN) paren_depth--;
                            current_token++;
                        }
                    }
                    
                    // Sauter le bloc then
                    if (TOK(current_token).type == TOKEN_LBRACE) {
                        int brace = 1;
                        current_token++;
                        while (current_token < token_count && brace > 0) {
                            if (TOK(current_token).type == TOKEN_LBRACE) brace++;
                            if (TOK(current_token).type == TOKEN_RBRACE) brace--;
                            current_token++;
                        }
                    } else {
                        while (current_token < token_count && TOK(current_token).type != TOKEN_SEMICOLON) {
                            current_token++;
                        }
                        if (TOK(current_token).type == TOKEN_SEMICOLON) {
                            current_token++;
                        }
                    }
                    
                    // Sauter récursivement les else if et else suivants
                    while (TOK(current_token).type == TOKEN_ELSE) {
                        current_token++; // Sauter TOKEN_ELSE
                        
                        if (TOK(current_token).type == TOKEN_IF) {
                            // Autre else if, continuer à sauter
                            current_token++;
                            
                            // Sauter condition
                            if (TOK(current_token).type == TOKEN_LPAREN) {
                                int paren = 1;
                                current_token++;
                                while (current_token < token_count && paren > 0) {
                                    if (TOK(current_token).type == TOKEN_LPAREN) paren++;
                                    if (TOK(current_token).type == TOKEN_RPAREN) paren--;
                                    current_token++;
                                }
                            }
                            
                            // Sauter bloc
                            if (TOK(current_token).type == TOKEN_LBRACE) {
                                int brace = 1;
                                current_token++;
                                while (current_token < token_count && brace > 0) {
                                    if (TOK(current_token).type == TOKEN_LBRACE) brace++;
                                    if (TOK(current_token).type == TOKEN_RBRACE) brace--;
                                    current_token++;
                                }
                            } else {
                                while (current_token < token_count && TOK(current_token).type != TOKEN_SEMICOLON) {
                                    current_token++;
                                }
                                if (TOK(current_token).type == TOKEN_SEMICOLON) {
                                    current_token++;
                                }
                            }
                        } else {
                            // else final, sauter et terminer
                            if (TOK(current_token).type == TOKEN_LBRACE) {
                                int brace = 1;
                                current_token++;
                                while (current_token < token_count && brace > 0) {
                                    if (TOK(current_token).type == TOKEN_LBRACE) brace++;
                                    if (TOK(current_token).type == TOKEN_RBRACE) brace--;
                                    current_token++;
                                }
                            } else {
                                while (current_token < token_count && TOK(current_token).type != TOKEN_SEMICOLON) {
                                    current_token++;
                                }
                                if (TOK(current_token).type == TOKEN_SEMICOLON) {
                                    current_token++;
                                }
                            }
                            break; // Fin du else final
                        }
                    }
                } else if (TOK(current_token).type == TOKEN_LBRACE) {
                    // else avec bloc
                    int brace = 1;
                    current_token++;
                    while (current_token < token_count && brace > 0) {
                        if (TOK(current_token).type == TOKEN_LBRACE) brace++;
                        if (TOK(current_token).type == TOKEN_RBRACE) brace--;
                        current_token++;
                    }
                } else {
                    // else sans bloc
                    while (current_token < token_count && TOK(current_token).type != TOKEN_SEMICOLON) {
                        current_token++;
                    }
                    if (TOK(current_token).type == TOKEN_SEMICOLON) {
                        current_token++;
                    }
                }
            }
        } else {
            current_token = temp_token;
            
            if (else_pos != -1 && TOK(else_pos - 1).type == TOKEN_ELSE) {
                current_token = else_pos;
                
                // Vérifier si c'est un "else if" ou juste "else"
                if (TOK(current_token).type == TOKEN_IF) {
                    // C'est un "else if", traiter comme un nouveau if
                    parse_statement();
                } else if (TOK(current_token).type == TOKEN_LBRACE) {
                    parse_block();
                } else {
                    parse_statement();
                }
            }
        }
    }
    // While
    else if (token.type == TOKEN_WHILE) {
        current_token++;
        
        if (TOK(current_token).type != TOKEN_LPAREN) {
            print_error("'(' attendu après while", token.line);
            return;
        }
        current_token++;
        
        int condition_start = current_token;
        ExprResult condition = evaluate_logical();
        int condition_end = current_token;
        
        if (TOK(current_token).type != TOKEN_RPAREN) {
            print_error("')' attendu", token.line);
            return;
        }
        current_token++;
        
        int body_start = current_token;
        
        while (is_true(condition) && !return_value.has_return) {
            int iteration = tmp_mark();
            current_token = body_start;
            
            // Réinitialiser continue_flag
            control_flow.continue_flag = false;
            
            if (TOK(current_token).type == TOKEN_LBRACE) {
                parse_block();
            } else {
                parse_statement();
            }
            
            // Si break, sortir
            if (control_flow.break_flag) {
                control_flow.break_flag = false;
                tmp_release(iteration);
                break;
            }
            if (return_value.has_return) {
                tmp_release(iteration);
                break;
            }
            
            tmp_release(iteration);
            current_token = condition_start;
            condition = evaluate_logical();
            current_token = condition_end;
            
            if (TOK(current_token).type == TOKEN_RPAREN) {
                current_token++;
            }
        }
        
        current_token = body_start;
        if (TOK(current_token).type == TOKEN_LBRACE) {
            int brace_count = 1;
            current_token++;
            while (current_token < token_count && brace_count > 0) {
                if (TOK(current_token).type == TOKEN_LBRACE) brace_count++;
                if (TOK(current_token).type == TOKEN_RBRACE) brace_count--;
                current_token++;
            }
        } else {
            while (current_token < token_count && TOK(current_token).type != TOKEN_SEMICOLON) {
                current_token++;
            }
            if (TOK(current_token).type == TOKEN_SEMICOLON) {
                current_token++;
            }
        }
    }
    // For
    else if (token.type == TOKEN_FOR) {
        current_token++;
        
        if (TOK(current_token).type != TOKEN_LPAREN) {
            print_error("'(' attendu après for", token.line);
            return;
        }
        current_token++;
        
        push_scope();
        
        parse_statement();
        
        int condition_start = current_token;
        ExprResult condition = evaluate_logical();
        
        if (TOK(current_token).type != TOKEN_SEMICOLON) {
            print_error("';' attendu", token.line);
            pop_scope();
            return;
        }
        current_token++;
        
        int increment_start = current_token;
        
        while (current_token < token_count && TOK(current_token).type != TOKEN_RPAREN) {
            current_token++;
        }
        int increment_end = current_token;
        
        if (TOK(current_token).type != TOKEN_RPAREN) {
            print_error("')' attendu", token.line);
            pop_scope();
            return;
        }
        current_token++;
        
        int body_start = current_token;
        
        while (is_true(condition) && !return_value.has_return) {
            int iteration = tmp_mark();
            current_token = body_start;
            
            control_flow.continue_flag = false;
            
            if (TOK(current_token).type == TOKEN_LBRACE) {
                parse_block();
            } else {
                parse_statement();
            }
            
            if (control_flow.break_flag) {
                control_flow.break_flag = false;
                tmp_release(iteration);
                break;
            }
            if (return_value.has_return) {
                tmp_release(iteration);
                break;
            }
            
            // Exécuter l'incrément seulement si pas de continue
            if (!control_flow.continue_flag) {
                current_token = increment_start;
                while (current_token < increment_end && TOK(current_token).type != TOKEN_RPAREN) {
                    if (TOK(current_token).type == TOKEN_IDENTIFIER) {
                        parse_statement();
                        break;
                    }
                    current_token++;
                }
            } else {
                // Même avec continue, exécuter l'incrément
                current_token = increment_start;
                while (current_token < increment_end && TOK(current_token).type != TOKEN_RPAREN) {
                    if (TOK(current_token).type == TOKEN_IDENTIFIER) {
                        parse_statement();
                        break;
                    }
                    current_token++;
                }
            }
            
            tmp_release(iteration);
            current_token = condition_start;
            condition = evaluate_logical();
        }
        
        pop_scope();
        
        current_token = body_start;
        if (TOK(current_token).type == TOKEN_LBRACE) {
            int brace_count = 1;
            current_token++;
            while (current_token < token_count && brace_count > 0) {
                if (TOK(current_token).type == TOKEN_LBRACE) brace_count++;
                if (TOK(current_token).type == TOKEN_RBRACE) brace_count--;
                current_token++;
            }
        } else {
            while (current_token < token_count && TOK(current_token).type != TOKEN_SEMICOLON) {
                current_token++;
            }
            if (TOK(current_token).type == TOKEN_SEMICOLON) {
                current_token++;
            }
        }
    }
    else {
        current_token++;
    }
}

// ============================================================================
// PARSER PRINCIPAL
// ============================================================================

void parser() {
    push_scope();
    
    while (current_token < token_count && TOK(current_token).type != TOKEN_EOF) {
        parse_statement();
    }
    
    pop_scope();
}

// ============================================================================
// GESTION DES IMPORTS
// ============================================================================

void process_import(const char *spec) {
    int line = TOK(current_token - 1).line;
    char *path = resolve_import(spec);
    if (path == NULL) {
        char error_msg[512];
        snprintf(error_msg, sizeof(error_msg), "Impossible d'ouvrir le fichier: %s", spec);
        print_error(error_msg, line);
        return;
    }
    
    // Chemins canoniques : un même fichier n'est chargé qu'une fois
    for (ImportedFile *f = imported_files; f != NULL; f = f->next) {
        if (strcmp(f->filepath, path) == 0) {
            free(path);
            return;
        }
    }
    
    size_t len = strlen(path);
    int native = len > 3 && strcmp(path + len - 3, ".so") == 0;
    char *source = NULL;
    if (!native && (source = read_file(path)) == NULL) {
        print_error("Lecture du module impossible", line);
        free(path);
        return;
    }
    
    // Enregistré AVANT le chargement : coupe les imports circulaires
    ImportedFile *new_import = calloc(1, sizeof(ImportedFile));
    new_import->filepath = path;
    new_import->next = imported_files;
    imported_files = new_import;
    
    if (native) {
        new_import->handle = load_native(path);
        return;
    }
    
    Token *saved_tokens = tokens;
    int saved_token_count = token_count;
    int saved_current_token = current_token;
    char *saved_dir = strdup(current_dir);
    
    lexer(source);
    free(source);
    current_token = 0;
    new_import->tokens = tokens;
    new_import->token_count = token_count;
    set_current_dir(path);
    
    // Fonctions et imports imbriqués uniquement, rien n'est exécuté
    while (current_token < token_count && TOK(current_token).type != TOKEN_EOF) {
        if (TOK(current_token).type == TOKEN_FUNC) {
            parse_function_declaration();
        } else if (TOK(current_token).type == TOKEN_IMPORT) {
            parse_statement();
        } else {
            current_token++;
        }
    }
    
    strcpy(current_dir, saved_dir);
    free(saved_dir);
    tokens = saved_tokens;
    token_count = saved_token_count;
    current_token = saved_current_token;
}
