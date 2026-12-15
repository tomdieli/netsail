CC ?= cc
PKG_CONFIG ?= pkg-config
BUILD_DIR := build
CPPFLAGS += -D_POSIX_C_SOURCE=200809L -Iinclude
CFLAGS ?= -O2
CFLAGS += -std=c99 -Wall -Wextra -Wpedantic -Wstrict-prototypes

NCURSES_CFLAGS := $(shell $(PKG_CONFIG) --cflags ncurses 2>/dev/null)
NCURSES_LIBS := $(shell $(PKG_CONFIG) --libs ncurses 2>/dev/null)
JSON_CFLAGS := $(shell $(PKG_CONFIG) --cflags json-c 2>/dev/null)
JSON_LIBS := $(shell $(PKG_CONFIG) --libs json-c 2>/dev/null)
SCENARIO_GENERATOR := $(BUILD_DIR)/scenario-importer
SCENARIO_IMPORT_SOURCE := data/source/scenarios.c data/source/sail.h
SCENARIO_CATALOG_TEST_OBJECT := $(BUILD_DIR)/tests/scenario_catalog_test.o
GAME_SESSION_TEST_OBJECT := $(BUILD_DIR)/tests/game_session_test.o
GAME_SESSION_OBJECT := $(BUILD_DIR)/src/shared/game_session.o

CLIENT_INCLUDES := -Isrc/client/shared -Isrc/client/command \
	-Isrc/shared \
	-Isrc/shared/rules/movement \
	-Isrc/client/ui/display -Isrc/client/ui/input \
	-Isrc/client/ui/inspect
PREVIEW_INCLUDES := $(CLIENT_INCLUDES) \
	-Itests/preview -Itests/preview/ui -Itests/fixtures

DISPLAY_SRC := src/client/ui/display/curses_display.c \
	src/client/ui/display/curses_display_map.c \
	src/client/ui/display/curses_display_status.c \
	src/client/ui/display/curses_display_log.c
INPUT_SRC := src/client/ui/input/curses_input.c \
	src/client/ui/input/curses_input_prompt.c \
	src/client/ui/input/curses_input_text.c \
	src/client/ui/input/curses_input_target.c \
	src/client/ui/input/curses_input_help.c
INSPECT_SRC := src/client/ui/inspect/curses_ship_reports.c
MOVEMENT_SRC := src/shared/rules/movement/movement.c \
	src/shared/rules/movement/movement_apply.c \
	src/shared/rules/movement/movement_notation.c \
	src/shared/rules/movement/movement_tables.c \
	src/shared/battle/contacts.c src/shared/battle/geometry.c \
	src/shared/battle/random.c
COMBAT_SRC := src/shared/rules/combat/combat.c \
	src/shared/rules/combat/combat_damage.c \
	src/shared/rules/combat/combat_geometry.c \
	src/shared/rules/combat/combat_targeting.c \
	src/shared/rules/combat/combat_tables.c
SERVER_SRC := src/server/main.c src/server/game_turn.c \
	src/server/game_movement.c src/server/game_unfouling.c \
	src/server/game_grappling.c src/server/game_combat.c \
	src/protocol.c src/protocol_messages.c \
	src/shared/scenario.c src/shared/game_session.c
PREVIEW_SRC := tests/preview/main.c \
	tests/preview/ui/curses_view.c tests/preview/ui/curses_actions.c \
	tests/preview/local_battle_preview.c \
	src/shared/scenario.c \
	$(DISPLAY_SRC) \
	$(INPUT_SRC) $(INSPECT_SRC) \
	src/client/command/command.c \
	$(MOVEMENT_SRC) \
	$(COMBAT_SRC) \
	src/client/shared/battle_helpers.c tests/fixtures/mock_battle.c
CLIENT_SRC := src/client/main.c src/protocol.c src/protocol_messages.c \
	src/shared/scenario.c $(DISPLAY_SRC) \
	$(INPUT_SRC) $(INSPECT_SRC) src/client/command/command.c \
	src/client/shared/battle_helpers.c $(MOVEMENT_SRC) $(COMBAT_SRC)

SERVER_OBJECTS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SERVER_SRC))
PREVIEW_OBJECTS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(PREVIEW_SRC))
CLIENT_OBJECTS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(CLIENT_SRC))
DISPLAY_OBJECTS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(DISPLAY_SRC))
MOVEMENT_OBJECTS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(MOVEMENT_SRC))
COMBAT_OBJECTS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(COMBAT_SRC))
PROTOCOL_TEST_OBJECT := $(BUILD_DIR)/tests/protocol_test.o
COMMAND_TEST_OBJECT := $(BUILD_DIR)/tests/command_test.o
MOVEMENT_TEST_OBJECT := $(BUILD_DIR)/tests/movement_test.o
COMBAT_TEST_OBJECT := $(BUILD_DIR)/tests/combat_test.o
PREVIEW_TEST_OBJECT := $(BUILD_DIR)/tests/preview/local_battle_preview_test.o
CURSES_ACTIONS_TEST_OBJECT := $(BUILD_DIR)/tests/preview/ui/curses_actions_test.o
GAME_TURN_TEST_OBJECT := $(BUILD_DIR)/tests/game_turn_test.o
GAME_MOVEMENT_TEST_OBJECT := $(BUILD_DIR)/tests/game_movement_test.o
GAME_UNFOULING_TEST_OBJECT := $(BUILD_DIR)/tests/game_unfouling_test.o
GAME_COMBAT_TEST_OBJECT := $(BUILD_DIR)/tests/game_combat_test.o
GAME_GRAPPLING_TEST_OBJECT := $(BUILD_DIR)/tests/game_grappling_test.o
MESSAGE_TEST_OBJECT := $(BUILD_DIR)/tests/message_test.o
ALL_OBJECTS := $(sort $(SERVER_OBJECTS) $(PREVIEW_OBJECTS) $(CLIENT_OBJECTS) \
	$(PROTOCOL_TEST_OBJECT) $(COMMAND_TEST_OBJECT) \
	$(MOVEMENT_TEST_OBJECT) $(COMBAT_TEST_OBJECT) $(PREVIEW_TEST_OBJECT) \
	$(CURSES_ACTIONS_TEST_OBJECT) \
	$(GAME_TURN_TEST_OBJECT) $(GAME_MOVEMENT_TEST_OBJECT) \
	$(GAME_UNFOULING_TEST_OBJECT) \
	$(GAME_GRAPPLING_TEST_OBJECT) \
	$(GAME_COMBAT_TEST_OBJECT) \
	$(SCENARIO_CATALOG_TEST_OBJECT) \
	$(GAME_SESSION_TEST_OBJECT) $(GAME_SESSION_OBJECT) \
	$(MESSAGE_TEST_OBJECT) $(BUILD_DIR)/src/protocol_messages.o \
	$(BUILD_DIR)/src/shared/scenario.o)
DEPENDENCIES := $(ALL_OBJECTS:.o=.d)

.PHONY: all check clean scenario-data

all: scenario-data $(BUILD_DIR)/netsail-server $(BUILD_DIR)/netsail-client \
	$(BUILD_DIR)/netsail-preview

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(SCENARIO_GENERATOR): tools/scenario_import.c $(SCENARIO_IMPORT_SOURCE) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(JSON_CFLAGS) -Idata/source \
		-o $@ tools/scenario_import.c data/source/scenarios.c \
		$(JSON_LIBS) $(LDLIBS)

scenario-data: $(SCENARIO_GENERATOR)
	mkdir -p data/scenarios
	$(SCENARIO_GENERATOR) data/scenarios

$(PREVIEW_OBJECTS): CPPFLAGS += $(NCURSES_CFLAGS) $(PREVIEW_INCLUDES)
$(PREVIEW_OBJECTS): CPPFLAGS += $(JSON_CFLAGS)
$(CLIENT_OBJECTS): CPPFLAGS += $(NCURSES_CFLAGS) $(JSON_CFLAGS) \
	$(CLIENT_INCLUDES)
$(SERVER_OBJECTS): CPPFLAGS += $(JSON_CFLAGS) -Isrc/shared \
	-Isrc/shared/rules/movement
$(COMMAND_TEST_OBJECT): CPPFLAGS += -Isrc/client/shared -Isrc/client/command \
	-Isrc/shared
$(MOVEMENT_TEST_OBJECT): CPPFLAGS += -Isrc/shared \
	-Isrc/shared/rules/movement
$(COMBAT_TEST_OBJECT): CPPFLAGS += -Isrc/client/shared -Isrc/shared \
	-Itests/fixtures
$(PREVIEW_TEST_OBJECT): CPPFLAGS += $(PREVIEW_INCLUDES)
$(CURSES_ACTIONS_TEST_OBJECT): CPPFLAGS += $(NCURSES_CFLAGS) \
	$(PREVIEW_INCLUDES)
$(GAME_TURN_TEST_OBJECT) $(GAME_MOVEMENT_TEST_OBJECT): CPPFLAGS += -Isrc/server \
	-Isrc/shared -Isrc/shared/rules/movement
$(MESSAGE_TEST_OBJECT) $(BUILD_DIR)/src/protocol_messages.o \
$(BUILD_DIR)/src/shared/scenario.o: CPPFLAGS += $(JSON_CFLAGS) -Isrc/shared
$(MESSAGE_TEST_OBJECT): CPPFLAGS += -Isrc/shared/rules/movement
$(SCENARIO_CATALOG_TEST_OBJECT): CPPFLAGS += $(JSON_CFLAGS) -Isrc/shared
$(GAME_SESSION_TEST_OBJECT): CPPFLAGS += -Isrc/shared

$(BUILD_DIR)/netsail-server: $(SERVER_OBJECTS) $(MOVEMENT_OBJECTS) \
	$(COMBAT_OBJECTS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(JSON_LIBS) $(LDLIBS)

$(BUILD_DIR)/netsail-preview: $(PREVIEW_OBJECTS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(NCURSES_LIBS) $(JSON_LIBS) $(LDLIBS)

$(BUILD_DIR)/netsail-client: $(CLIENT_OBJECTS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(NCURSES_LIBS) $(JSON_LIBS) $(LDLIBS)

$(BUILD_DIR)/protocol-test: $(PROTOCOL_TEST_OBJECT) \
	$(BUILD_DIR)/src/protocol.o | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/command-test: $(COMMAND_TEST_OBJECT) \
	$(BUILD_DIR)/src/client/command/command.o | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/movement-test: $(MOVEMENT_TEST_OBJECT) $(MOVEMENT_OBJECTS) \
	| $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/combat-test: $(COMBAT_TEST_OBJECT) $(COMBAT_OBJECTS) \
	$(BUILD_DIR)/src/shared/battle/geometry.o \
	$(BUILD_DIR)/src/shared/battle/random.o \
	$(BUILD_DIR)/tests/fixtures/mock_battle.o | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/local-battle-preview-test: $(PREVIEW_TEST_OBJECT) \
	$(BUILD_DIR)/tests/preview/local_battle_preview.o \
	$(BUILD_DIR)/src/client/shared/battle_helpers.o $(MOVEMENT_OBJECTS) \
	$(COMBAT_OBJECTS) $(BUILD_DIR)/tests/fixtures/mock_battle.o | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/curses-actions-test: $(CURSES_ACTIONS_TEST_OBJECT) \
	$(BUILD_DIR)/tests/preview/ui/curses_actions.o \
	$(BUILD_DIR)/tests/preview/local_battle_preview.o \
	$(patsubst %.c,$(BUILD_DIR)/%.o,$(INPUT_SRC)) \
	$(patsubst %.c,$(BUILD_DIR)/%.o,$(INSPECT_SRC)) \
	$(DISPLAY_OBJECTS) \
	$(BUILD_DIR)/src/client/command/command.o \
	$(BUILD_DIR)/src/client/shared/battle_helpers.o \
	$(MOVEMENT_OBJECTS) $(COMBAT_OBJECTS) \
	$(BUILD_DIR)/tests/fixtures/mock_battle.o | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(NCURSES_LIBS) $(LDLIBS)

$(BUILD_DIR)/game-turn-test: $(GAME_TURN_TEST_OBJECT) \
	$(BUILD_DIR)/src/server/game_turn.o | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/game-movement-test: $(GAME_MOVEMENT_TEST_OBJECT) \
	$(BUILD_DIR)/src/server/game_movement.o \
	$(BUILD_DIR)/src/server/game_turn.o \
	$(BUILD_DIR)/src/server/game_unfouling.o $(GAME_SESSION_OBJECT) \
	$(MOVEMENT_OBJECTS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(GAME_UNFOULING_TEST_OBJECT): CPPFLAGS += -Isrc/server -Isrc/shared
$(BUILD_DIR)/game-unfouling-test: $(GAME_UNFOULING_TEST_OBJECT) \
	$(BUILD_DIR)/src/server/game_unfouling.o \
	$(BUILD_DIR)/src/server/game_turn.o $(GAME_SESSION_OBJECT) \
	$(BUILD_DIR)/src/shared/battle/contacts.o \
	$(BUILD_DIR)/src/shared/battle/random.o | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(GAME_COMBAT_TEST_OBJECT): CPPFLAGS += -Isrc/server -Isrc/shared
$(GAME_GRAPPLING_TEST_OBJECT): CPPFLAGS += -Isrc/server -Isrc/shared
$(BUILD_DIR)/game-combat-test: $(GAME_COMBAT_TEST_OBJECT) \
	$(BUILD_DIR)/src/server/game_combat.o \
	$(BUILD_DIR)/src/server/game_turn.o \
	$(BUILD_DIR)/src/shared/game_session.o \
	$(BUILD_DIR)/src/shared/battle/geometry.o $(COMBAT_OBJECTS) \
	$(BUILD_DIR)/src/shared/battle/random.o | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/game-grappling-test: $(GAME_GRAPPLING_TEST_OBJECT) \
	$(BUILD_DIR)/src/server/game_grappling.o \
	$(BUILD_DIR)/src/server/game_turn.o \
	$(BUILD_DIR)/src/shared/game_session.o \
	$(BUILD_DIR)/src/shared/battle/geometry.o \
	$(BUILD_DIR)/src/shared/battle/contacts.o \
	$(BUILD_DIR)/src/shared/battle/random.o \
	$(COMBAT_OBJECTS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/message-test: $(MESSAGE_TEST_OBJECT) \
	$(BUILD_DIR)/src/protocol_messages.o \
	$(BUILD_DIR)/src/shared/scenario.o $(MOVEMENT_OBJECTS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(JSON_LIBS) $(LDLIBS)

$(BUILD_DIR)/scenario-catalog-test: $(SCENARIO_CATALOG_TEST_OBJECT) \
	$(BUILD_DIR)/src/shared/scenario.o | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(JSON_LIBS) $(LDLIBS)

$(BUILD_DIR)/game-session-test: $(GAME_SESSION_TEST_OBJECT) \
	$(GAME_SESSION_OBJECT) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

check: scenario-data $(BUILD_DIR)/protocol-test $(BUILD_DIR)/command-test \
	$(BUILD_DIR)/movement-test $(BUILD_DIR)/combat-test \
	$(BUILD_DIR)/local-battle-preview-test $(BUILD_DIR)/game-turn-test \
	$(BUILD_DIR)/curses-actions-test \
	$(BUILD_DIR)/game-movement-test $(BUILD_DIR)/game-unfouling-test \
	$(BUILD_DIR)/game-combat-test \
	$(BUILD_DIR)/game-grappling-test \
	$(BUILD_DIR)/message-test \
	$(BUILD_DIR)/scenario-catalog-test $(BUILD_DIR)/game-session-test
	$(BUILD_DIR)/protocol-test
	$(BUILD_DIR)/command-test
	$(BUILD_DIR)/movement-test
	$(BUILD_DIR)/combat-test
	$(BUILD_DIR)/local-battle-preview-test
	$(BUILD_DIR)/curses-actions-test
	$(BUILD_DIR)/game-turn-test
	$(BUILD_DIR)/game-movement-test
	$(BUILD_DIR)/game-unfouling-test
	$(BUILD_DIR)/game-combat-test
	$(BUILD_DIR)/game-grappling-test
	$(BUILD_DIR)/message-test
	$(BUILD_DIR)/scenario-catalog-test
	$(BUILD_DIR)/game-session-test

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPENDENCIES)
