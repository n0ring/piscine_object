SRC		=	$(addprefix src/, main.cpp Network.cpp Train.cpp Input.cpp Route.cpp Report.cpp Simulation.cpp)

OBJDIR	=	obj
SRCDIR	=	src
OBJ		=	$(addprefix $(OBJDIR)/, $(notdir $(SRC:.cpp=.o)))
NAME	=	train
CXX		=	g++
CPPFLAGS	+=	-I include
CXXFLAGS	+=	-std=c++11 -Wall -Wextra -Werror
DEPENDS	=	$(OBJ:.o=.d)

.PHONY: all clean fclean re x test

all: $(NAME)

$(NAME): $(OBJ) Makefile
	$(CXX) $(LDFLAGS) $(OBJ) $(LDLIBS) -o $@

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp Makefile | $(OBJDIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR):
	mkdir $(OBJDIR)

clean:
	rm -rf $(OBJDIR)

fclean: clean
	rm -f $(NAME)

re: fclean
	$(MAKE) all

x: all
	./$(NAME) examples/network.txt examples/trains.txt

test: all
	python3 tests/check.py ./$(NAME)

-include $(DEPENDS)
