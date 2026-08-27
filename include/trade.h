//
// Created by rohit on 8/23/26.
//

#pragma once

#include "order.h"

struct Trade {
    OrderId restingOrderId;
    OrderId aggressingOrderId;
    Price price;
    Quantity quantity;
};
