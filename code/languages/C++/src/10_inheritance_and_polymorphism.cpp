// -----------------------------------------------------------------------------
// 10_inheritance_and_polymorphism.cpp - One Interface, Many Implementations
//
// Concept: Public inheritance ("is-a"), protected members, construction and
//          destruction order, static vs dynamic dispatch, virtual / override /
//          final, abstract classes (pure virtual functions), virtual
//          destructors, object slicing, how vtables work, virtual calls during
//          construction, and dynamic_cast.
// Use Case: Plugin systems, GUI widgets, device drivers, game entities, and
//          any time code must work with "some kind of Shape" without knowing
//          which kind until runtime.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/10_inheritance_and_polymorphism.cpp -o 10_poly
// Run:     ./10_poly
// -----------------------------------------------------------------------------

#include <iostream>  // std::cout.
#include <memory>    // std::unique_ptr, std::make_unique (lesson 14 covers them fully).
#include <numbers>   // std::numbers::pi (C++20).
#include <string>    // std::string.
#include <vector>    // std::vector.

// -----------------------------------------------------------------------------
// STEP 1: AN ABSTRACT BASE CLASS (an "interface")
// A function declared `virtual ... = 0` is PURE VIRTUAL: it has no body here,
// and every concrete derived class must provide one. A class with at least one
// pure virtual function is ABSTRACT: you cannot create objects of it, only of
// classes derived from it.
// -----------------------------------------------------------------------------
class Shape {
public:
    explicit Shape(std::string name) : name_{std::move(name)}
    {
        std::cout << "    Shape(" << name_ << ") constructed\n";
    }

    // VIRTUAL DESTRUCTOR: mandatory for any class meant to be deleted through
    // a base pointer. Without it, `delete base_ptr` would run only ~Shape and
    // skip the derived destructor: undefined behaviour and usually a leak.
    // Core Guideline C.35: a base class destructor should be either public and
    // virtual, or protected and non-virtual.
    virtual ~Shape()
    {
        std::cout << "    ~Shape(" << name_ << ")\n";
    }

    virtual double area() const = 0;              // Pure virtual: "every Shape has an area".
    virtual double perimeter() const = 0;

    // A virtual function WITH a default implementation; derived classes MAY override.
    virtual std::string describe() const
    {
        return name_ + " with area " + std::to_string(area());
    }

    // A NON-virtual function: always Shape's version, chosen at compile time.
    const std::string& name() const { return name_; }

    // Polymorphic base classes should not be copied (see slicing, STEP 5).
    Shape(const Shape&) = delete;
    Shape& operator=(const Shape&) = delete;

protected:                                        // Visible to derived classes, hidden from everyone else.
    std::string name_;
};

// -----------------------------------------------------------------------------
// STEP 2: DERIVED CLASSES
// `class Circle : public Shape` means "a Circle IS-A Shape": anywhere a Shape&
// or Shape* is expected, a Circle can be used. The derived class constructor
// must initialize its base FIRST, in the member initializer list.
// `override` (C++11) asks the compiler to verify that this really overrides a
// base virtual function. A typo in the name or a missing const becomes a
// compile error instead of a silent new function.
// -----------------------------------------------------------------------------
class Circle : public Shape {
public:
    explicit Circle(double radius) : Shape{"circle"}, radius_{radius}
    {
        std::cout << "    Circle constructed\n";
    }
    ~Circle() override { std::cout << "    ~Circle\n"; }

    double area() const override { return std::numbers::pi * radius_ * radius_; }
    double perimeter() const override { return 2.0 * std::numbers::pi * radius_; }

private:
    double radius_;
};

class Rectangle : public Shape {
public:
    Rectangle(double w, double h) : Shape{"rectangle"}, width_{w}, height_{h} {}
    ~Rectangle() override { std::cout << "    ~Rectangle\n"; }

    double area() const override { return width_ * height_; }
    double perimeter() const override { return 2.0 * (width_ + height_); }

    std::string describe() const override         // Extends the base behaviour...
    {
        return Shape::describe() + " (" + std::to_string(width_) + " x " + std::to_string(height_) + ")";
    }                                             // ...by calling it explicitly with Shape::.

protected:
    double width_;
    double height_;
};

// `final` on a class: nobody may derive from Square. It also lets the compiler
// "devirtualize" calls on a Square (turn them into direct, inlinable calls),
// because no further override can exist.
class Square final : public Rectangle {
public:
    explicit Square(double side) : Rectangle{side, side}
    {
        name_ = "square";                         // Allowed: name_ is protected.
    }   // Notice in the output: Shape's constructor still printed "rectangle",
        // because this body runs only AFTER every base has been fully built.
    ~Square() override { std::cout << "    ~Square\n"; }
};
// class Cube : public Square {};                 // ERROR: cannot derive from final class.

// A function written against the INTERFACE works with every present and future
// Shape. It is compiled once and never needs to change when new shapes appear.
void report(const Shape& shape)
{
    std::cout << "  " << shape.describe() << ", perimeter " << shape.perimeter() << '\n';
}

// -----------------------------------------------------------------------------
// STEP 3: STATIC VERSUS DYNAMIC DISPATCH
// For a NON-virtual function, the compiler chooses the function from the
// STATIC type (the declared type of the pointer/reference). For a VIRTUAL
// function, the choice is made at runtime from the DYNAMIC type (the type of
// the actual object).
// -----------------------------------------------------------------------------
struct Animal {
    virtual ~Animal() = default;
    std::string kind() const { return "animal"; }          // Non-virtual.
    virtual std::string sound() const { return "..."; }    // Virtual.
};
struct Dog : Animal {
    std::string kind() const { return "dog"; }             // HIDES Animal::kind (does not override).
    std::string sound() const override { return "woof"; }  // Overrides.
};

// -----------------------------------------------------------------------------
// STEP 4: HOW VIRTUAL CALLS WORK - THE VTABLE
// For every class with virtual functions the compiler builds one static table,
// the VTABLE, holding pointers to that class's implementations:
//     Circle's vtable:  [ ~Circle, ~Circle(deleting), Circle::area, Circle::perimeter, Shape::describe ]
// Every object of such a class carries a hidden first member, the VPTR, which
// points to its class's vtable (set by the constructor). A call
// `shape.area()` becomes:
//     mov rax, [rdi]        ; load the vptr from the object
//     call [rax + 16]       ; call the function stored in the area() slot
// Cost: one extra pointer per object, two memory loads, and an indirect call
// that the optimizer usually cannot inline. Negligible for most code; it
// matters in tight inner loops over millions of objects.
// -----------------------------------------------------------------------------
struct Plain { int value; };
struct WithVirtual { virtual ~WithVirtual() = default; int value; };

// -----------------------------------------------------------------------------
// STEP 6: VIRTUAL CALLS DURING CONSTRUCTION
// While the Base constructor runs, the Derived part does not exist yet, so the
// vptr points to Base's vtable and virtual calls go to BASE versions. (Calling
// a PURE virtual function at that moment is undefined behaviour.)
// -----------------------------------------------------------------------------
struct Base {
    Base() { std::cout << "  inside Base(): who() says " << who() << '\n'; }
    virtual ~Base() = default;
    virtual std::string who() const { return "Base"; }
};
struct Derived : Base {
    Derived() { std::cout << "  inside Derived(): who() says " << who() << '\n'; }
    std::string who() const override { return "Derived"; }
};

int main()
{
    std::cout << "--- STEP 1/2: construction order (base first) and polymorphism ---\n";
    {
        std::vector<std::unique_ptr<Shape>> shapes;     // Owning pointers to the BASE type.
        shapes.push_back(std::make_unique<Circle>(1.0));
        shapes.push_back(std::make_unique<Rectangle>(2.0, 3.0));
        shapes.push_back(std::make_unique<Square>(4.0));
        std::cout << "  reports:\n";
        for (const auto& shape : shapes) {
            report(*shape);                             // One call site, three behaviours.
        }
        std::cout << "  destruction (derived part first, thanks to the virtual destructor):\n";
    }                                                   // unique_ptr deletes through Shape*.
    // Shape s{"x"};                                    // ERROR: Shape is abstract.

    std::cout << "\n--- STEP 3: static vs dynamic dispatch ---\n";
    Dog rex;
    const Animal& as_animal = rex;                      // Static type Animal, dynamic type Dog.
    std::cout << "  via Dog&    : kind=" << rex.kind() << ", sound=" << rex.sound() << '\n';
    std::cout << "  via Animal& : kind=" << as_animal.kind()      // Non-virtual: Animal::kind!
              << ", sound=" << as_animal.sound() << '\n';         // Virtual: Dog::sound.

    std::cout << "\n--- STEP 4: the cost of the vptr ---\n";
    std::cout << "  sizeof(Plain) = " << sizeof(Plain)
              << ", sizeof(WithVirtual) = " << sizeof(WithVirtual)
              << " (8-byte vptr + int + 4 bytes padding)\n";

    // -------------------------------------------------------------------------
    // STEP 5: OBJECT SLICING
    // Copying a derived object INTO a base object (by value) copies only the
    // base part; the derived part is "sliced off" and the copy's vptr is the
    // BASE vtable. The result is well-defined but almost always a logic bug.
    // Industrial Note: Pass polymorphic objects by reference or pointer, never
    // by value, and delete the copy operations of polymorphic bases (as Shape
    // does) so the compiler rejects slicing outright.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 5: object slicing ---\n";
    Animal sliced = rex;                                // Copies only the Animal part of rex.
    std::cout << "  sliced copy says: " << sliced.sound() << "  (the Dog part is gone)\n";
    // Circle c{1.0}; Shape copy = c;                   // ERROR for Shape: copy is deleted.

    std::cout << "\n--- STEP 6: virtual calls inside constructors ---\n";
    {
        Derived d;
        std::cout << "  after construction: who() says " << d.who() << '\n';
    }

    // -------------------------------------------------------------------------
    // STEP 7: dynamic_cast - asking "what are you really?"
    // dynamic_cast<Derived*>(base_ptr) checks the object's real type at
    // runtime (using RTTI stored next to the vtable). It returns nullptr if the
    // object is not a Derived (or throws std::bad_cast for references).
    // Industrial Note: Frequent dynamic_casts signal a design problem; prefer
    // adding a virtual function to the interface. static_cast<Derived*> is
    // unchecked and UB if you are wrong.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 7: dynamic_cast ---\n";
    Circle circle{2.0};
    Square square{3.0};
    for (Shape* s : {static_cast<Shape*>(&circle), static_cast<Shape*>(&square)}) {
        if (const auto* rect = dynamic_cast<const Rectangle*>(s)) {
            std::cout << "  " << s->name() << " IS a Rectangle (area " << rect->area() << ")\n";
        } else {
            std::cout << "  " << s->name() << " is NOT a Rectangle\n";
        }
    }
    std::cout << "  (locals circle and square are destroyed next)\n";
    return 0;
}

// -----------------------------------------------------------------------------
// BUGS THIS LESSON PROTECTS YOU FROM (never executed)
#if 0
struct NoVirtualDtor { ~NoVirtualDtor() {} virtual void f() {} };
struct Leaky : NoVirtualDtor { std::vector<int> big = std::vector<int>(1000); };
NoVirtualDtor* p = new Leaky;
delete p;                     // UB: ~Leaky never runs, `big` leaks. (-Wdelete-non-virtual-dtor)

struct Base2 { virtual void draw() const; };
struct Oops : Base2 { void draw(); };           // Missing const: a NEW function, not an override!
struct Safe : Base2 { void draw() override; };  // ERROR at compile time: thanks, override.
#endif
//
// DESIGN NOTES
//  - Prefer composition ("has-a": a Car HAS an Engine member) over inheritance
//    unless you truly need substitutability ("is-a").
//  - Multiple inheritance is legal; the "diamond" (B and C both derive from A,
//    D derives from B and C) duplicates A unless B and C use `virtual public A`.
//    Inheriting from several pure interfaces is the common, safe use.
//  - Alternatives to virtual functions: templates/concepts (static
//    polymorphism, lesson 12) and std::variant + std::visit (lesson 18).
// -----------------------------------------------------------------------------
