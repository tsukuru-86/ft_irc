NAME        = ircserv

CXX         = c++
CXXFLAGS    = -Wall -Wextra -Werror -std=c++98

INCDIR      = includes
OBJDIR      = objs

SRCS        = srcs/main.cpp \
              srcs/Server.cpp \
              srcs/Client.cpp \
              srcs/Message.cpp \
              srcs/Channel.cpp \
              srcs/commands/Auth.cpp \
              srcs/commands/Misc.cpp \
              srcs/commands/Messaging.cpp \
              srcs/commands/Channel.cpp

OBJS        = $(patsubst srcs/%.cpp, $(OBJDIR)/%.o, $(SRCS))

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(NAME) $(OBJS)

$(OBJDIR)/%.o: srcs/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I$(INCDIR) -c $< -o $@

clean:
	rm -rf $(OBJDIR)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re
